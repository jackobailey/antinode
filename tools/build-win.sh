#!/bin/bash
# Makes Antinode.vst3 for Windows (64-bit, Windows 10 and later) on any computer, with zig: bash tools/build-win.sh "<zig command>" <folder for the result> [programs too, for the tests]
set -e; cd "$(dirname "$0")/.."; ZIG="$1"; OUT="$2"; VER=$(cat VERSION); T="$OUT/parts"; mkdir -p "$T"
FLAGS="-target x86_64-windows.win10-gnu -std=c++17 -O2 -fvisibility=hidden -ffp-contract=off -fno-math-errno -fno-strict-aliasing -fno-sanitize=all -DRELEASE=1 -DVERSION=\"$VER\" -DUNICODE -D_UNICODE -Ithird/vst3sdk -w -g0"
LIBS="-lole32 -luser32 -lgdi32 -lshell32 -ladvapi32"; jobs=(); for f in engine/*.cpp plugin/{desk,store,vst,page,pane-win}.cpp; do $ZIG c++ $FLAGS -c "$f" -o "$T/$(basename "$f" .cpp).o" & jobs+=($!); done; for j in "${jobs[@]}"; do wait $j; done
B="$OUT/Antinode.vst3"; rm -rf "$B"; mkdir -p "$B/Contents/x86_64-win" "$B/Contents/Resources"; $ZIG c++ -target x86_64-windows.win10-gnu -shared -s -o "$T/Antinode.dll" "$T"/*.o $LIBS
cp "$T/Antinode.dll" "$B/Contents/x86_64-win/Antinode.vst3"; cp third/webview2/WebView2Loader.dll "$B/Contents/x86_64-win/"; cp LICENCES.txt "$B/Contents/Resources/"; ls -la "$B/Contents/x86_64-win"
