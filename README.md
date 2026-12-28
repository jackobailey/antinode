# Antinode

A drum and cymbal synthesizer. The drums are nothing but sine waves, worked out from how skins vibrate. This folder makes the plugin (VST3 for Mac and Windows, Audio Unit for Mac) out of the browser version, and makes the same sound.

- `engine/` the synthesizer (`fast-bank.c`, the same file the browser version is built from), the drums, cymbals and room (moved over from the browser's `drum-model.js`, `cymbal-model.js` and `room-model.js` line by line), the kit, and `player`, which plays it. Nothing here knows about plugins.
- `plugin/` `desk` ties the kit, the sound, the host and the window together. `vst.cpp` is what a VST3 host sees, `au.mm` what an Audio Unit host such as GarageBand or Logic sees. `pane-mac.cpp` shows the window on a Mac, `pane-win.cpp` on Windows, with Microsoft's WebView2. `store` keeps people's own kits.
- `plugin/window/` what is added to the browser version's window to live in a plugin.
- `tools/` `kits.js` and `window.js` make `engine/kits.inc` and `plugin/window.inc` out of the browser version. `xcode.sh` makes the VST3 and the Audio Unit for both kinds of Mac, into `build/out` (`bash tools/xcode.sh`). `build-mac.sh` makes the VST3 alone, on any computer, with zig. `build-win.sh` does the same for Windows: `bash tools/build-win.sh zig build/win` (made with zig 0.17.1).
- `tests/` see below.
- `browser/` the browser version all this is made from.
- `third/` Steinberg's VST 3 kit, version 3.8.1. Only `pluginterfaces` goes into the plugin. To fetch it again: https://github.com/steinbergmedia/vst3sdk, tag v3.8.1_build_84, with the submodules base, cmake, pluginterfaces and public.sdk. Also three files from Microsoft's WebView2 kit, version 1.0.4443.33 (https://www.nuget.org/packages/Microsoft.Web.WebView2), and a small header of our own that it needs. `WebView2Loader.dll` goes into the Windows plugin.

After a change to the browser version: run both tools, then the tests.

## Tests
- `models.js` and `models.cpp`: every number the models give, against the browser's.
- `kits.js` and `kits.cpp`: every kit played through both, and one taken from the other.
- `desk.cpp`: notes, automation, saving, damaged songs, many threads at once, no memory asked for on the sound's thread. Also run with the thread and address checkers.
- `host.cpp` and `window.js`: the window used as a person would, with the real plugin behind it.
- `cost.cpp`, `peaks.cpp`: processor and memory.
- `mac-host.cpp` (VST3), `mac-au.mm` (Audio Unit) and `mac-pane.mm` (the window alone): small hosts for a Mac, which play the plugin and use its window without installing it. Set `ANTINODE_FOLDER` to a new folder for each first, so that they leave a person's kits alone.
- `win-real.js`: the Windows version on real Windows, with Microsoft's own web view: `win-host.cpp`, a small host, opens the plugin, and a real mouse pointer and keyboard use it. GitHub does this after every push (`.github/workflows/windows.yml`), and keeps the pictures and the finished plugin with each run.
- `win.sh`: the Windows version without Windows, under Wine: the sound tests as Windows programs, and the same small host with `win-page.c` standing in for Microsoft's web view. `win-keys.js`: the page's part in handing the keyboard back.
- Steinberg's own validator, which comes with their kit (`win-validator.sh` makes it for Windows), and Apple's: `auval -v aumu drum Antn` once the Audio Unit is installed.

## How it differs from the browser
- Notes start on the next step of 64 samples, so up to 1.4 ms late.
- Songs at 88.2 kHz and up run the synthesizer at a half or a quarter of that, and fill in. The plugin tells the host how late that makes it (under 0.6 ms).
- A key at velocity 100 is exactly as hard as the force knob says.
- People's own kits are files in `~/Library/Application Support/Antinode/Kits` (`%APPDATA%\Antinode\Kits` on Windows), one each, in the same form as the browser's.

## Never to change
The VST3's number in `vst.cpp`, the Audio Unit's three codes in `au.mm`, and the knobs' numbers in `engine/kit.h`. Songs find the plugin and its knobs by them.
