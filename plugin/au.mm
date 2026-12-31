/* Antinode as an Audio Unit, for GarageBand, Logic and other Mac programs that do not load VST3. The same desk, sound and window as vst.cpp, written straight on Apple's headers. Needs Xcode's tools. */
#import <AppKit/AppKit.h>
#import <AudioToolbox/AudioToolbox.h>
#import <AudioToolbox/AUCocoaUIView.h>
#include "desk.h"
#include "page.h"
#include "pane.h"
#include <algorithm>
#include <cmath>
#include <os/lock.h>
#include <pthread.h>
using antinode::Desk;
/* Never to change: songs find the plugin by these. */
static constexpr OSType TYPE = kAudioUnitType_MusicDevice, WHICH = 'drum', MAKER = 'Antn';
static constexpr AudioUnitPropertyID SELF = 64137;                    /* our own window asks for the object behind the unit by this number */
static const int LAST_KIT_AT = (int)antinode::presets().size() - 1;
struct Unit;

/* ---------- The window ---------- */
@interface AntinodeView01 : NSView
- (instancetype)initWith:(Unit *)u;
- (void)shut;
@end
@interface AntinodeWindow01 : NSObject <AUCocoaUIBase>
@end

/* ---------- The instrument ---------- */
struct Unit : Desk::Host {
  struct Listener { AudioUnitPropertyID id; AudioUnitPropertyListenerProc proc; void *data; }; struct Watcher { AURenderCallback proc; void *data; };
  AudioComponentInstance me = nullptr; Desk desk; double rate = 44100; UInt32 most = 1156, bouncing = 0; bool on = false; OSStatus wrong = noErr; std::mutex lists; std::vector<Listener> listeners; HostCallbackInfo host{};
  std::atomic<const std::vector<Watcher> *> watchers{ nullptr }; std::vector<std::unique_ptr<const std::vector<Watcher>>> kept;      /* the sound may be reading an old list, so they are all kept until the end */
  /* One round of sound fills every output at once, whichever the host asks for first, and the rest are handed over as it comes for them. ago: how many rounds since it last came for each. Those it never comes for, as a program that has room for only two channels does, stay in the main one. */
  static constexpr UInt32 BUSES = 1 + antinode::OUTS; std::vector<float> own[BUSES][2]; int ago[BUSES]; bool given[BUSES] = {}, loud = false; antinode::Outs outs; Float64 when = -1; UInt32 filled = 0;
  os_unfair_lock door = OS_UNFAIR_LOCK_INIT; antinode::Note waiting[2048]; antinode::Score now; int count = 0;      /* what the host has asked for since the last round, in the order it came: notes, hands on cymbals, the pedal, and changes of where notes land */
  bool down[128] = {}, held[128] = {}; SInt32 presetAt = 0; NSString *presetName = nil; __weak AntinodeView01 *view = nil;
  Unit() { desk.host = this; named(); std::fill(ago, ago + BUSES, 1000); } ~Unit() { desk.host = nullptr; }
  void named() { presetAt = (SInt32)std::lround(desk.turned(antinode::KIT_CHOICE) * LAST_KIT_AT); presetName = @(antinode::presets()[(size_t)presetAt].name.c_str()); }

  /* what the desk tells the host */
  void event(AudioUnitEventType t, int k) { AudioUnitEvent e{}; e.mEventType = t; e.mArgument.mParameter = { me, (AudioUnitParameterID)k, kAudioUnitScope_Global, 0 }; AUEventListenerNotify(nullptr, nullptr, &e); }
  void changed(AudioUnitPropertyID id) { std::vector<Listener> l; { std::lock_guard<std::mutex> g(lists); l = listeners; } for (auto &q : l) if (q.id == id) q.proc(q.data, me, id, kAudioUnitScope_Global, 0); }
  void begin(int k) override { event(kAudioUnitEvent_BeginParameterChangeGesture, k); } void perform(int k, double) override { event(kAudioUnitEvent_ParameterValueChange, k); } void end(int k) override { event(kAudioUnitEvent_EndParameterChangeGesture, k); }
  void everything() { changed(kAudioUnitProperty_ParameterList); changed(kAudioUnitProperty_ParameterInfo); changed(kAudioUnitProperty_PresentPreset); AudioUnitParameter any{ me, kAUParameterListener_AnyParameter, kAudioUnitScope_Global, 0 }; AUParameterListenerNotify(nullptr, nullptr, &any); }
  void renamed() override { named(); everything(); } void dirty() override { changed(kAudioUnitProperty_ClassInfo); }

  /* knobs. The host sees the kit as a list, and every other knob as 0 to 1 */
  static double round(int k, double v) { return std::min(1., std::max(0., k == antinode::KIT_CHOICE ? v / LAST_KIT_AT : v)); } static double value(int k, double x) { return k == antinode::KIT_CHOICE ? std::round(x * LAST_KIT_AT) : x; }
  /* Hosts play automation with this too, from whichever of their threads is making the sound. Only the main one is where a person turns things. */
  OSStatus turn(AudioUnitParameterID k, AudioUnitScope s, double v, UInt32 at) { if (s != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope; if (Desk::indexOf((int)k) < 0 && !antinode::isMacro((int)k)) return kAudioUnitErr_InvalidParameter; if (antinode::isSpot((int)k) && on && (at || !pthread_main_np())) place((int)k, round((int)k, v), (int)at); else if (pthread_main_np()) desk.turnFromHost((int)k, round((int)k, v)); else desk.turn((int)k, round((int)k, v)); return noErr; }
  /* Where a note lands is changed at the moment the host says, so it waits with the notes for the next round. */
  void place(int k, double x, int at) { os_unfair_lock_lock(&door); antinode::Note *last = count && waiting[count - 1].knob == k && waiting[count - 1].at == at ? waiting + count - 1 : nullptr; for (int i = count - 1; !last && i >= 0 && waiting[i].knob >= 0; i--) if (waiting[i].knob == k && waiting[i].at == at) last = waiting + i; const bool room = last || count < 1024; if (last) last->velocity = x; else if (room) waiting[count++] = { at, 0, x, k }; os_unfair_lock_unlock(&door); if (!room) desk.turn(k, x); }
  double turned(int k) { double x = -1; os_unfair_lock_lock(&door); for (int i = count - 1; x < 0 && i >= 0; i--) if (waiting[i].knob == k) x = waiting[i].velocity; os_unfair_lock_unlock(&door); return x < 0 ? desk.turned(k) : x; }

  /* ---- a song's own copy ---- */
  CFPropertyListRef save() { const std::string s = desk.save(); return CFBridgingRetain(@{ @"version": @0, @"type": @((SInt32)TYPE), @"subtype": @((SInt32)WHICH), @"manufacturer": @((SInt32)MAKER), @"name": presetName, @"antinode": [NSData dataWithBytes:s.data() length:s.size()] }); }
  OSStatus load(CFPropertyListRef from) {
    NSDictionary *d = (__bridge id)from; if (![d isKindOfClass:NSDictionary.class]) return kAudioUnitErr_InvalidPropertyValue; const auto is = [&](NSString *k, OSType want) { NSNumber *n = d[k]; return [n isKindOfClass:NSNumber.class] && (OSType)n.intValue == want; }; if (!is(@"type", TYPE) || !is(@"subtype", WHICH) || !is(@"manufacturer", MAKER)) return kAudioUnitErr_InvalidPropertyValue;
    NSData *b = d[@"antinode"]; if (![b isKindOfClass:NSData.class] || !desk.load(std::string((const char *)b.bytes, b.length))) return kAudioUnitErr_InvalidPropertyValue; NSString *n = d[@"name"]; presetAt = -1; presetName = [n isKindOfClass:NSString.class] ? [n copy] : @"Antinode"; everything(); return noErr;
  }

  /* ---- everything a host may ask. `real`: false when it only wants to know how much there is ---- */
  struct Answer { OSStatus wrong = noErr; bool writable = false; std::vector<unsigned char> bytes; template <class T> void put(const T &v) { const auto *p = (const unsigned char *)&v; bytes.insert(bytes.end(), p, p + sizeof v); } };
  AudioStreamBasicDescription format() const { AudioStreamBasicDescription f{}; f.mSampleRate = rate; f.mFormatID = kAudioFormatLinearPCM; f.mFormatFlags = (AudioFormatFlags)kAudioFormatFlagsNativeFloatPacked | (AudioFormatFlags)kAudioFormatFlagIsNonInterleaved; f.mBytesPerPacket = f.mBytesPerFrame = 4; f.mFramesPerPacket = 1; f.mChannelsPerFrame = 2; f.mBitsPerChannel = 32; return f; }
  Answer ask(AudioUnitPropertyID id, AudioUnitScope scope, AudioUnitElement el, bool real) {
    Answer a; const bool whole = scope == kAudioUnitScope_Global, out = scope == kAudioUnitScope_Output; const auto no = [&](OSStatus e) { a.wrong = e; return a; }; const auto cf = [&](CFTypeRef (^make)()) { a.put(real ? make() : (CFTypeRef) nullptr); };
    switch (id) {
      case kAudioUnitProperty_StreamFormat: case kAudioUnitProperty_SampleRate: if (!whole && !out) return no(kAudioUnitErr_InvalidScope); if (el >= (out ? BUSES : 1)) return no(kAudioUnitErr_InvalidElement); a.writable = true; if (id == kAudioUnitProperty_SampleRate) a.put((Float64)rate); else a.put(format()); return a;
      case kAudioUnitProperty_ElementCount: a.put((UInt32)(whole ? 1 : out ? BUSES : 0)); return a;
      case kAudioUnitProperty_ElementName: if (!out) return no(kAudioUnitErr_InvalidScope); if (el >= BUSES) return no(kAudioUnitErr_InvalidElement); cf(^{ return (CFTypeRef)CFBridgingRetain(@(el ? antinode::OUT_NAMES[el - 1] : "Stereo out")); }); return a;
      case kAudioUnitProperty_ParameterList: if (whole) { for (int i = 0; i < antinode::KNOBS; i++) a.put((AudioUnitParameterID)Desk::knobAt(i)); for (int i = 0; i < antinode::MACROS; i++) a.put((AudioUnitParameterID)antinode::macroKnob(i)); } return a;
      case SELF: a.put((void *)this); return a;
      default: break;
    }
    if (!whole) return no(kAudioUnitErr_InvalidScope);
    switch (id) {
      case kAudioUnitProperty_ClassInfo: a.writable = true; cf(^{ return (CFTypeRef)save(); }); break;
      case kAudioUnitProperty_ParameterInfo: { if (Desk::indexOf((int)el) < 0 && !antinode::isMacro((int)el)) return no(kAudioUnitErr_InvalidParameter); AudioUnitParameterInfo q{}; if (real) info((int)el, q); a.put(q); break; }
      case kAudioUnitProperty_ParameterValueStrings: { if (el != (AudioUnitElement)antinode::KIT_CHOICE) return no(Desk::indexOf((int)el) < 0 ? kAudioUnitErr_InvalidParameter : kAudioUnitErr_InvalidProperty); cf(^{ NSMutableArray *l = [NSMutableArray array]; for (auto &p : antinode::presets()) [l addObject:@(p.name.c_str())]; return (CFTypeRef)CFBridgingRetain(l); }); break; }
      case kAudioUnitProperty_ParameterStringFromValue: a.put(AudioUnitParameterStringFromValue{}); break;
      case kAudioUnitProperty_ParameterValueFromString: a.put(AudioUnitParameterValueFromString{}); break;
      case kAudioUnitProperty_Latency: a.put((Float64)(Desk::lateAt(rate) / rate)); break;
      case kAudioUnitProperty_TailTime: a.put((Float64)desk.tail()); break;
      case kAudioUnitProperty_SupportedNumChannels: a.put(AUChannelInfo{ 0, 2 }); break;
      case kAudioUnitProperty_MaximumFramesPerSlice: a.writable = true; a.put(most); break;
      case kAudioUnitProperty_LastRenderError: a.put(wrong); if (real) wrong = noErr; break;
      case kAudioUnitProperty_OfflineRender: a.writable = true; a.put(bouncing); break;
      case kAudioUnitProperty_HostCallbacks: a.writable = true; a.put(host); break;
      case kAudioUnitProperty_FactoryPresets: cf(^{ static std::vector<AUPreset> all; static CFMutableArrayRef l; static dispatch_once_t once; dispatch_once(&once, ^{ l = CFArrayCreateMutable(nullptr, 0, nullptr); for (auto &p : antinode::presets()) all.push_back({ (SInt32)all.size(), (CFStringRef)CFBridgingRetain(@(p.name.c_str())) }); for (auto &p : all) CFArrayAppendValue(l, &p); }); return (CFTypeRef)CFRetain(l); }); break;
      case kAudioUnitProperty_PresentPreset: a.writable = true; a.put(AUPreset{ presetAt, real ? (CFStringRef)CFBridgingRetain(presetName) : nullptr }); break;
      case kAudioUnitProperty_CocoaUI: { if (!*Pane::kind()) return no(kAudioUnitErr_InvalidProperty); AudioUnitCocoaViewInfo v{}; if (real) { v.mCocoaAUViewBundleLocation = (CFURLRef)CFBridgingRetain([NSBundle bundleForClass:AntinodeWindow01.class].bundleURL); v.mCocoaAUViewClass[0] = (CFStringRef)CFBridgingRetain(NSStringFromClass(AntinodeWindow01.class)); } a.put(v); break; }
      case kMusicDeviceProperty_InstrumentCount: a.put((UInt32)0); break;
      default: return no(kAudioUnitErr_InvalidProperty);
    }
    return a;
  }
  void info(int k, AudioUnitParameterInfo &q) {
    static Desk fresh; const std::string n = desk.title(k); std::strncpy(q.name, n.c_str(), sizeof q.name - 1); q.cfNameString = (CFStringRef)CFBridgingRetain(@(n.c_str())); q.minValue = 0; q.maxValue = 1; q.defaultValue = (AudioUnitParameterValue)value(k, fresh.turned(k)); q.flags = kAudioUnitParameterFlag_HasCFNameString | kAudioUnitParameterFlag_CFNameRelease | kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable;
    if (k == antinode::KIT_CHOICE) { q.unit = kAudioUnitParameterUnit_Indexed; q.maxValue = (AudioUnitParameterValue)LAST_KIT_AT; } else if (antinode::isPad(k, antinode::MUTE)) q.unit = kAudioUnitParameterUnit_Boolean; else { q.unit = kAudioUnitParameterUnit_Generic; q.flags |= kAudioUnitParameterFlag_ValuesHaveStrings | kAudioUnitParameterFlag_IsHighResolution; }
  }
  OSStatus get(AudioUnitPropertyID id, AudioUnitScope scope, AudioUnitElement el, void *to, UInt32 *size) {
    if (!size) return kAudio_ParamError; const Answer a = ask(id, scope, el, to != nullptr); if (a.wrong) return a.wrong; const UInt32 all = (UInt32)a.bytes.size(); if (!to) { *size = all; return noErr; } if (*size < all && id != kAudioUnitProperty_ParameterList) return kAudioUnitErr_InvalidPropertyValue;
    if (id == kAudioUnitProperty_ParameterStringFromValue) { auto *q = (AudioUnitParameterStringFromValue *)to; const int k = (int)q->inParamID; if (Desk::indexOf(k) < 0 && !antinode::isMacro(k)) return kAudioUnitErr_InvalidParameter; q->outString = (CFStringRef)CFBridgingRetain(@(desk.text(k, q->inValue ? round(k, *q->inValue) : desk.turned(k)).c_str())); }
    else if (id == kAudioUnitProperty_ParameterValueFromString) { auto *q = (AudioUnitParameterValueFromString *)to; const int k = (int)q->inParamID; double x = 0; if (Desk::indexOf(k) < 0 && !antinode::isMacro(k)) return kAudioUnitErr_InvalidParameter; if (!q->inString || !desk.read(k, ((__bridge NSString *)q->inString).UTF8String ?: "", x)) return kAudioUnitErr_InvalidPropertyValue; q->outValue = (AudioUnitParameterValue)value(k, x); }
    else { *size = std::min(*size, all); std::memcpy(to, a.bytes.data(), *size); return noErr; } *size = all; return noErr;
  }
  OSStatus set(AudioUnitPropertyID id, AudioUnitScope scope, AudioUnitElement el, const void *from, UInt32 size) {
    const Answer a = ask(id, scope, el, false); if (a.wrong) return a.wrong; if (!a.writable) return kAudioUnitErr_PropertyNotWritable; if (!from || size < a.bytes.size()) return kAudioUnitErr_InvalidPropertyValue; const auto fast = [&](double r) -> OSStatus { if (!(r >= 16000 && r <= 768000)) return kAudioUnitErr_FormatNotSupported; if (r == rate) return noErr; if (on) return kAudioUnitErr_Initialized; rate = r; changed(kAudioUnitProperty_Latency); return noErr; };
    switch (id) {
      case kAudioUnitProperty_SampleRate: return fast(*(const Float64 *)from);
      case kAudioUnitProperty_StreamFormat: { const auto &f = *(const AudioStreamBasicDescription *)from, g = format(); if (f.mFormatID != g.mFormatID || f.mChannelsPerFrame != 2 || f.mBitsPerChannel != 32 || !(f.mFormatFlags & kAudioFormatFlagIsFloat) || !(f.mFormatFlags & kAudioFormatFlagIsNonInterleaved) || (f.mFormatFlags & kAudioFormatFlagIsBigEndian)) return kAudioUnitErr_FormatNotSupported; return fast(f.mSampleRate); }
      case kAudioUnitProperty_ClassInfo: return load(*(const CFPropertyListRef *)from);
      case kAudioUnitProperty_MaximumFramesPerSlice: { const UInt32 n = *(const UInt32 *)from; if (n == most) return noErr; if (on) return kAudioUnitErr_Initialized; if (!n || n > 1u << 20) return kAudioUnitErr_InvalidPropertyValue; most = n; changed(id); return noErr; }
      case kAudioUnitProperty_OfflineRender: bouncing = *(const UInt32 *)from; desk.offline(bouncing != 0); return noErr;
      case kAudioUnitProperty_HostCallbacks: if (size < sizeof(HostCallbackInfo)) return kAudioUnitErr_InvalidPropertyValue; host = *(const HostCallbackInfo *)from; return noErr;
      case kAudioUnitProperty_PresentPreset: { const AUPreset p = *(const AUPreset *)from; if (p.presetNumber > LAST_KIT_AT) return kAudioUnitErr_InvalidPropertyValue; if (p.presetNumber >= 0) { desk.choose((int)p.presetNumber); named(); presetAt = p.presetNumber; } else { presetAt = p.presetNumber; presetName = p.presetName ? [(__bridge NSString *)p.presetName copy] : @"Antinode"; } changed(id); return noErr; }
      default: return kAudioUnitErr_PropertyNotWritable;
    }
  }

  /* ---- sound ---- */
  OSStatus start() { if (on) return noErr; for (auto &o : own) for (auto &b : o) b.assign(most, 0); when = -1; filled = 0; for (int i = 0; i < count; i++) if (waiting[i].knob >= 0) desk.turn(waiting[i].knob, waiting[i].velocity); count = 0; std::fill(down, down + 128, false); std::fill(held, held + 128, false); desk.activate(rate); on = true; return noErr; } OSStatus stop() { if (on) desk.deactivate(); on = false; return noErr; }
  void note(int n, double v, UInt32 at) { if (n < 0 || n > 127) return; os_unfair_lock_lock(&door); if (count < 2048) waiting[count++] = { (int)at, n, v }; down[n] = v > 0; os_unfair_lock_unlock(&door); }
  void grab(int n, double v, UInt32 at) { os_unfair_lock_lock(&door); if (count < 2048) waiting[count++] = { (int)at, n, v, antinode::GRAB }; held[n] = v > 0; os_unfair_lock_unlock(&door); }      /* a hand on a cymbal */
  OSStatus midi(UInt32 status, UInt32 a, UInt32 b, UInt32 at) { if (!on) return kAudioUnitErr_Uninitialized; const UInt32 s = status & 0xf0; if (s == 0x90) note((int)(a & 127), (b & 127) / 127., at); else if (s == 0x80) note((int)(a & 127), 0, at); else if (s == 0xb0 && a == 120) desk.silence(); else if (s == 0xb0 && a == 123) for (int i = 0; i < 128; i++) if (down[i]) note(i, 0, at); if (s == 0xa0) grab((int)(a & 127), (b & 127) / 127., at); if (s == 0xb0) { desk.midi((int)(a & 127), (b & 127) / 127.); for (int c : antinode::CONTROLS) if ((int)a == c) place(antinode::CONTROL + c, (b & 127) / 127., (int)at); } if (s == 0xd0) desk.midi(antinode::MIDI_AT, (a & 127) / 127.); if (s == 0xe0) desk.midi(antinode::MIDI_BEND, ((b & 127) * 128 + (a & 127)) / 16383.); if (s == 0xb0 && a == 121) for (int i = 0; i < 128; i++) if (held[i]) grab(i, 0, at); return noErr; }
  void watch(AudioUnitRenderActionFlags f, const AudioTimeStamp *t, UInt32 bus, UInt32 n, AudioBufferList *io) { if (const auto *l = watchers.load(std::memory_order_acquire)) for (const Watcher &w : *l) { AudioUnitRenderActionFlags q = f; w.proc(w.data, &q, t, bus, n, io); } }
  /* Another round. Every output the host has come for lately gets its own share. */
  void another(UInt32 n) {
    now.clear(); os_unfair_lock_lock(&door); for (int notes = 1; notes >= 0; notes--) for (int i = 0; i < count; i++) { const antinode::Note &q = waiting[i]; const int at = std::min(std::max(0, q.at), (int)n - 1); if (notes && q.knob < 0) now.note(at, q.note, q.velocity, q.knob); else if (!notes && q.knob >= 0 && !now.place(at, q.knob, q.velocity)) desk.turn(q.knob, q.velocity); } count = 0; os_unfair_lock_unlock(&door);
    Float64 beat = 0, tempo = 120; Boolean playing = false; if (host.beatAndTempoProc) host.beatAndTempoProc(host.hostUserData, &beat, &tempo); if (host.musicalTimeLocationProc) { UInt32 delta = 0; Float32 num = 4, den = 4; Float64 down = 0, sample = 0; host.musicalTimeLocationProc(host.hostUserData, &delta, &num, &den, &down, &beat, &sample, &playing); } desk.clock(tempo > 1 ? tempo : 120, beat, playing);
    outs.asked = 0; for (UInt32 b = 1; b < BUSES; b++) if (ago[b] < 1000 && ++ago[b] <= 16) { outs.asked |= 1u << (b - 1); for (int i = 0; i < 2; i++) outs.to[b - 1][i] = own[b][i].data(); }
    loud = desk.play(own[0][0].data(), own[0][1].data(), (int)n, now.all(), now.size(), &outs); std::fill(given, given + BUSES, false); filled = n;
  }
  OSStatus render(AudioUnitRenderActionFlags *flags, const AudioTimeStamp *t, UInt32 bus, UInt32 n, AudioBufferList *io) {
    AudioUnitRenderActionFlags none = 0; if (!flags) flags = &none; if (!t || !io) return kAudio_ParamError; if (!on) return wrong = kAudioUnitErr_Uninitialized; if (bus >= BUSES) return wrong = kAudioUnitErr_InvalidElement; if (n > most) return wrong = kAudioUnitErr_TooManyFramesToProcess; if (io->mNumberBuffers != 2) return wrong = kAudio_ParamError;
    watch(*flags | kAudioUnitRenderAction_PreRender, t, bus, n, io);
    if (n && (given[bus] || t->mSampleTime != when || n != filled)) { another(n); when = t->mSampleTime; } if (n) { given[bus] = true; ago[bus] = 0; }      /* the same moment again for the same output is a new round too: some hosts never say what time it is */
    const bool any = n && (bus ? outs.asked & outs.loud & 1u << (bus - 1) : loud); for (int i = 0; i < 2; i++) { auto &b = io->mBuffers[i]; const float *from = own[bus][i].data(); if (!b.mData) b.mData = (void *)from; b.mNumberChannels = 1; b.mDataByteSize = n * 4; if (any) { if (b.mData != from) std::memcpy(b.mData, from, n * 4); } else if (n) std::memset(b.mData, 0, n * 4); }
    if (n) { if (any) *flags &= ~(AudioUnitRenderActionFlags)kAudioUnitRenderAction_OutputIsSilence; else *flags |= kAudioUnitRenderAction_OutputIsSilence; } watch(*flags | kAudioUnitRenderAction_PostRender, t, bus, n, io); return noErr;
  }
  void rewatch(void (^change)(std::vector<Watcher> &)) { std::lock_guard<std::mutex> g(lists); const auto *old = watchers.load(); std::vector<Watcher> l; if (old) l = *old; change(l); kept.push_back(std::make_unique<const std::vector<Watcher>>(std::move(l))); watchers.store(kept.back().get(), std::memory_order_release); }
};

@implementation AntinodeView01 { Unit *unit; std::unique_ptr<Pane> pane; int w, h; bool ready; }
- (instancetype)initWith:(Unit *)u {
  double a, b; u->desk.windowSize(a, b); if (!(self = [super initWithFrame:NSMakeRect(0, 0, (int)a, (int)b)])) return nil; unit = u; w = (int)a; h = (int)b; ready = false; __unsafe_unretained AntinodeView01 *me = self;
  pane = Pane::make((__bridge void *)self, w, h, [me] { return [me page]; }, [me](const std::string &m) { [me hear:m]; }, [me] { [me tick]; }); return self;
}
- (std::string)page { ready = false; return unit ? antinode::pageWith(unit->desk.boot()) : ""; }
- (void)tick { if (!ready || !unit || !pane || !self.window) return; const std::string n = unit->desk.news(); if (!n.empty()) pane->run("window.antinode&&antinode.told(" + n + ")"); }
- (void)hear:(const std::string &)m {
  if (!unit || !pane) return; ready = true; unit->desk.hear(m); const auto q = unit->desk.wish(); if (q.typing >= 0) pane->typing(q.typing != 0);
  if (q.resize) { const int a = (int)(q.w + .5), b = (int)(q.h + .5); if (a != w || b != h) { w = a; h = b; [self setFrameSize:NSMakeSize(w, h)]; pane->size(w, h); } }
}
- (void)shut { if (!unit) return; Unit *u = unit; unit = nullptr; pane.reset(); u->desk.windowGone(); }
- (void)dealloc { [self shut]; }
@end
@implementation AntinodeWindow01
- (unsigned)interfaceVersion { return 0; }
- (NSView *)uiViewForAudioUnit:(AudioUnit)au withSize:(NSSize)size { void *p = nullptr; UInt32 n = sizeof p; if (AudioUnitGetProperty(au, SELF, kAudioUnitScope_Global, 0, &p, &n) || !p) return nil; Unit *u = (Unit *)p; [u->view shut]; AntinodeView01 *v = [[AntinodeView01 alloc] initWith:u]; u->view = v; return v; }
@end

/* ---------- What a host finds in the file ---------- */
struct Held { AudioComponentPlugInInterface face; Unit *u; };
#define U (((Held *)self)->u)
static OSStatus opened(void *self, AudioComponentInstance i) { U->me = i; return noErr; }
static OSStatus closed(void *self) { @autoreleasepool { Unit *u = U; if (AntinodeView01 *v = u->view) { if (NSThread.isMainThread) [v shut]; else dispatch_sync(dispatch_get_main_queue(), ^{ [v shut]; }); } u->stop(); delete u; delete (Held *)self; } return noErr; }
static OSStatus initialize(void *self) { return U->start(); } static OSStatus uninitialize(void *self) { return U->stop(); } static OSStatus reset(void *self, AudioUnitScope, AudioUnitElement) { U->desk.silence(); return noErr; }
static OSStatus propertyInfo(void *self, AudioUnitPropertyID id, AudioUnitScope s, AudioUnitElement e, UInt32 *size, Boolean *writable) { @autoreleasepool { const auto a = U->ask(id, s, e, false); if (a.wrong) return a.wrong; if (size) *size = (UInt32)a.bytes.size(); if (writable) *writable = a.writable; return noErr; } }
static OSStatus getProperty(void *self, AudioUnitPropertyID id, AudioUnitScope s, AudioUnitElement e, void *to, UInt32 *size) { @autoreleasepool { return U->get(id, s, e, to, size); } } static OSStatus setProperty(void *self, AudioUnitPropertyID id, AudioUnitScope s, AudioUnitElement e, const void *from, UInt32 size) { @autoreleasepool { return U->set(id, s, e, from, size); } }
static OSStatus addListener(void *self, AudioUnitPropertyID id, AudioUnitPropertyListenerProc p, void *d) { std::lock_guard<std::mutex> g(U->lists); U->listeners.push_back({ id, p, d }); return noErr; }
static OSStatus dropListener(void *self, AudioUnitPropertyID id, AudioUnitPropertyListenerProc p) { std::lock_guard<std::mutex> g(U->lists); auto &l = U->listeners; l.erase(std::remove_if(l.begin(), l.end(), [&](auto &q) { return q.id == id && q.proc == p; }), l.end()); return noErr; }
static OSStatus dropListenerOf(void *self, AudioUnitPropertyID id, AudioUnitPropertyListenerProc p, void *d) { std::lock_guard<std::mutex> g(U->lists); auto &l = U->listeners; l.erase(std::remove_if(l.begin(), l.end(), [&](auto &q) { return q.id == id && q.proc == p && q.data == d; }), l.end()); return noErr; }
static OSStatus addWatcher(void *self, AURenderCallback p, void *d) { U->rewatch(^(std::vector<Unit::Watcher> &l) { l.push_back({ p, d }); }); return noErr; } static OSStatus dropWatcher(void *self, AURenderCallback p, void *d) { U->rewatch(^(std::vector<Unit::Watcher> &l) { l.erase(std::remove_if(l.begin(), l.end(), [&](auto &q) { return q.proc == p && q.data == d; }), l.end()); }); return noErr; }
static OSStatus getParameter(void *self, AudioUnitParameterID k, AudioUnitScope s, AudioUnitElement, AudioUnitParameterValue *v) { if (!v) return kAudio_ParamError; if (s != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope; if (Desk::indexOf((int)k) < 0 && !antinode::isMacro((int)k)) return kAudioUnitErr_InvalidParameter; *v = (AudioUnitParameterValue)Unit::value((int)k, antinode::isSpot((int)k) ? U->turned((int)k) : U->desk.turned((int)k)); return noErr; }
static OSStatus setParameter(void *self, AudioUnitParameterID k, AudioUnitScope s, AudioUnitElement, AudioUnitParameterValue v, UInt32 at) { return U->turn(k, s, v, at); }
static OSStatus schedule(void *self, const AudioUnitParameterEvent *e, UInt32 n) {
  for (UInt32 i = 0; e && i < n; i++) if (e[i].scope == kAudioUnitScope_Global && (Desk::indexOf((int)e[i].parameter) >= 0 || antinode::isMacro((int)e[i].parameter))) {
    const int k = (int)e[i].parameter; const bool now = e[i].eventType == kParameterEvent_Immediate; const auto &a = e[i].eventValues.immediate; const auto &b = e[i].eventValues.ramp; const double x = Unit::round(k, now ? a.value : b.endValue); if (!antinode::isSpot(k) || !U->on) { U->desk.turn(k, x); continue; }
    if (!now) U->place(k, Unit::round(k, b.startValue), std::max(0, (int)b.startBufferOffset)); U->place(k, x, now ? (int)a.bufferOffset : std::max(0, (int)b.startBufferOffset) + (int)b.durationInFrames);
  }
  return noErr;
}
static OSStatus render(void *self, AudioUnitRenderActionFlags *f, const AudioTimeStamp *t, UInt32 bus, UInt32 n, AudioBufferList *io) { return U->render(f, t, bus, n, io); }
static OSStatus midi(void *self, UInt32 s, UInt32 a, UInt32 b, UInt32 at) { return U->midi(s, a, b, at); } static OSStatus sysex(void *, const UInt8 *, UInt32) { return noErr; }
static OSStatus startNote(void *self, MusicDeviceInstrumentID, MusicDeviceGroupID, NoteInstanceID *id, UInt32 at, const MusicDeviceNoteParams *p) { if (!p || p->argCount < 2) return kAudio_ParamError; if (!U->on) return kAudioUnitErr_Uninitialized; const int n = (int)std::lround(p->mPitch); if (id) *id = (NoteInstanceID)n; U->note(n, std::min(1.f, p->mVelocity / 127), at); return noErr; }
static OSStatus stopNote(void *self, MusicDeviceGroupID, NoteInstanceID id, UInt32 at) { if (!U->on) return kAudioUnitErr_Uninitialized; U->note((int)id, 0, at); return noErr; }
static AudioComponentMethod lookup(SInt16 s) {
  switch (s) {
#define CASE(name, f) case name: return (AudioComponentMethod)f;
    CASE(kAudioUnitInitializeSelect, initialize) CASE(kAudioUnitUninitializeSelect, uninitialize) CASE(kAudioUnitGetPropertyInfoSelect, propertyInfo) CASE(kAudioUnitGetPropertySelect, getProperty) CASE(kAudioUnitSetPropertySelect, setProperty) CASE(kAudioUnitAddPropertyListenerSelect, addListener) CASE(kAudioUnitRemovePropertyListenerSelect, dropListener) CASE(kAudioUnitRemovePropertyListenerWithUserDataSelect, dropListenerOf)
    CASE(kAudioUnitAddRenderNotifySelect, addWatcher) CASE(kAudioUnitRemoveRenderNotifySelect, dropWatcher) CASE(kAudioUnitGetParameterSelect, getParameter) CASE(kAudioUnitSetParameterSelect, setParameter) CASE(kAudioUnitScheduleParametersSelect, schedule) CASE(kAudioUnitRenderSelect, render) CASE(kAudioUnitResetSelect, reset)
    CASE(kMusicDeviceMIDIEventSelect, midi) CASE(kMusicDeviceSysExSelect, sysex) CASE(kMusicDeviceStartNoteSelect, startNote) CASE(kMusicDeviceStopNoteSelect, stopNote)
  }
  return nullptr;
}
extern "C" __attribute__((visibility("default"))) void *AntinodeFactory(const AudioComponentDescription *) { try { return new Held{ { opened, closed, lookup, nullptr }, new Unit }; } catch (...) { return nullptr; } }
