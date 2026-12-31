# How Antinode is built and tested

- `engine/` the synthesizer (`fast-bank.c`), the drums, cymbals and room, the kit, and `player`, which plays it. Nothing here knows about plugins.
- `plugin/` `desk` ties the kit, the sound, the host and the window together. `vst.cpp` is what a VST3 host sees, `au.mm` what an Audio Unit host such as GarageBand or Logic sees. `pane-mac.cpp` shows the window on a Mac, `pane-win.cpp` on Windows, with Microsoft's WebView2. `store` keeps people's own kits.
- `plugin/window/` the window, which is a web page kept inside the plugin. `page/` is the page itself; the files beside it are what it needs to live in a plugin.
- `tools/` see below.
- `tests/` see below.
- `third/` Steinberg's VST 3 kit, version 3.8.1: only `pluginterfaces`, all the plugin needs (https://github.com/steinbergmedia/vst3sdk, tag v3.8.1_build_84). Also three files from Microsoft's WebView2 kit, version 1.0.4443.33 (https://www.nuget.org/packages/Microsoft.Web.WebView2), and a small header of our own that it needs.

## Building
- **Mac**, with Xcode: `bash tools/xcode.sh` makes the VST3 and the Audio Unit, for Apple and Intel processors, in `build/out`. `bash tools/pkg.sh` then makes the installer.
- **Windows**, on any computer, with [zig](https://ziglang.org) 0.17.1: `bash tools/build-win.sh zig build/win`.
- `build-mac.sh` makes the Mac VST3 alone, on any computer, with zig.
- After a change to the page or the kits: `node tools/window.js` and `node tools/kits.js > engine/kits.inc`, then the tests.
- `pictures.js` and then `pictures.py` make the pictures on the front page, and `gifs.js` the moving ones.

## Making a new version
Say what is new in `docs/release.md`, with the number of the new version somewhere in it, change `VERSION` and push. GitHub builds both versions, tests them, and makes the release. The files are always called `Antinode-Mac.pkg` and `Antinode-Windows.zip`, so the links on the front page never change.

## Tests
`bash tests/run.sh build/run` runs these, on Linux:
- `models.js` and `models.cpp`: the window draws with one set of models and the sound is made with another. Every number of the two is compared.
- `kits.js` and `kits.cpp`: every kit played through the plugin's synthesizer and the first one (`reference/`), and one taken from the other.
- `engine.cpp`: what must hold when drums are changed while they ring, hit for minutes on end, or sent notes no drum has.
- `desk.cpp`: notes, automation, saving, damaged songs, many threads at once, no memory asked for on the sound's thread. Also run with the thread and address checkers.
- `vst.cpp`: the VST3 itself, called the way a music program calls it.
- `host.cpp` and `window.js`: the window used as a person would, with the real plugin behind it.

And by themselves:
- `win-real.js`: the Windows version on real Windows, with Microsoft's own web view. `win-host.cpp`, a small host, opens the plugin, and a real mouse pointer and keyboard use it. GitHub does this after every change, and keeps the pictures.
- `win.sh`: the Windows version without Windows, under Wine, with `win-page.c` standing in for Microsoft's web view. `win-keys.js`: the page's part in handing the keyboard back.
- `mac-host.cpp` (VST3), `mac-au.mm` (Audio Unit) and `mac-pane.mm` (the window alone): small hosts for a Mac, which play the plugin and use its window without installing it. `bash tests/mac.sh build/mac` runs the first two. `ANTINODE_FOLDER` gives each a folder of its own, so that they leave a person's kits alone.
- `cost.cpp`, `peaks.cpp`: processor and memory.
- Steinberg's own validator (`win-validator.sh` makes it for Windows), and Apple's: `auval -v aumu drum Antn` once the Audio Unit is installed.

## Good to know
- Notes start on the next step of 64 samples, so up to 1.4 ms late.
- Songs at 88.2 kHz and up run the synthesizer at a half, a quarter or an eighth of that, and fill in. The plugin tells the host how late that makes it (about 0.6 ms at most).
- A key at velocity 100 is exactly as hard as the force knob says.
- The host can change where a drum is hit (`PLACE` and `TOWARDS` in `engine/kit.h`) at any sample, and every note lands where it was last put. All the other knobs are turned once a block. `Score` in `plugin/desk.h` puts notes and places in order.
- What an electronic drum kit sends is in [drum-kits.md](drum-kits.md). `Kit::pads` in `engine/kit.cpp` works out ahead what each of its notes plays and the hi-hat at seventeen openings, and `Player` follows the pedal. Before a pedal is heard, not one sample differs from 0.1.2. The plugin decides that by itself and keeps it with the song; the window has no part in it. In a VST3 the pedal and the places come in as four knobs after all the others, which is how VST3 hands over controllers.
- Knobs that came later than 0.1.1 are at the end of the host's list, as some hosts know a knob by where it is in there.

## Never to change
The VST3's number in `vst.cpp`, the Audio Unit's three codes in `au.mm`, and the knobs' numbers in `engine/kit.h` and their order in `Desk::knobAt`. Songs find the plugin and its knobs by them.
