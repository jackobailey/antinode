#!/bin/bash
# Makes the test programs for Windows, on any computer: bash tests/win-build.sh "<zig command>" <folder build-win.sh wrote to>
set -e; cd "$(dirname "$0")/.."; ZIG="$1"; OUT="$2"; T="$OUT/t"; P="$OUT/parts"; mkdir -p "$T" "$OUT/fake" "$OUT/none"; F="-target x86_64-windows.win10-gnu -O2 -ffp-contract=off -fno-math-errno -fno-strict-aliasing -fno-sanitize=all -w"; E="$P/bank.o $P/cymbal-model.o $P/drum-model.o $P/json.o $P/kit.o $P/player.o $P/room-model.o"
cp "$OUT/Antinode.vst3/Contents/x86_64-win/Antinode.vst3" "$OUT/fake/"; cp "$OUT/fake/Antinode.vst3" "$OUT/none/"
$ZIG cc $F -shared tests/win-page.c -lole32 -luser32 -o "$OUT/fake/WebView2Loader.dll" & $ZIG c++ $F -std=c++17 -DRELEASE=1 -Ithird/vst3sdk tests/win-host.cpp -lole32 -luser32 -lgdi32 -o "$T/host.exe" & for t in models kits; do $ZIG c++ $F -std=c++17 tests/$t.cpp $E -o "$T/$t.exe" & done; $ZIG c++ $F -std=c++17 tests/desk.cpp "$P/desk.o" "$P/store.o" $E -o "$T/desk.exe"; wait
ls "$T"/{host,models,kits,desk}.exe "$OUT/fake/WebView2Loader.dll" > /dev/null
