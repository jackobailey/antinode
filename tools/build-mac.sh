#!/bin/bash
# Makes Antinode.vst3 for both kinds of Mac, on any computer, with zig. tools/build-mac.sh <zig command> <folder for the result>
set -e; cd "$(dirname "$0")/.."; ZIG="$1"; OUT="$2"; VER=$(cat VERSION); T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
FLAGS="-std=c++17 -O2 -fvisibility=hidden -fvisibility-inlines-hidden -ffp-contract=off -fno-math-errno -fno-strict-aliasing -fno-sanitize=all -DRELEASE=1 -DVERSION=\"$VER\" -Ithird/vst3sdk -w -g0"
one() { local f p=(); mkdir -p "$T/$1"; for f in engine/*.cpp plugin/{desk,store,vst,page,pane-mac}.cpp; do $ZIG c++ -target $2 $FLAGS -c "$f" -o "$T/$1/$(basename "$f" .cpp).o" & p+=($!); done; for f in "${p[@]}"; do wait $f; done; $ZIG c++ -target $2 -shared -s -o "$T/$1.dylib" "$T/$1"/*.o -Wl,-dead_strip -Wl,-install_name,@rpath/Antinode; }
one arm aarch64-macos.11.0; one intel x86_64-macos.10.15
B="$OUT/Antinode.vst3"; rm -rf "$B"; mkdir -p "$B/Contents/MacOS" "$B/Contents/Resources"; python3 tools/fat.py "$B/Contents/MacOS/Antinode" "$T/arm.dylib" "$T/intel.dylib"; chmod +x "$B/Contents/MacOS/Antinode"; printf 'BNDL????' > "$B/Contents/PkgInfo"; cp LICENCES.txt "$B/Contents/Resources/"
cat > "$B/Contents/Info.plist" <<P
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleDevelopmentRegion</key><string>en</string>
<key>CFBundleExecutable</key><string>Antinode</string>
<key>CFBundleIdentifier</key><string>audio.antinode.vst3</string>
<key>CFBundleInfoDictionaryVersion</key><string>6.0</string>
<key>CFBundleName</key><string>Antinode</string>
<key>CFBundlePackageType</key><string>BNDL</string>
<key>CFBundleSignature</key><string>????</string>
<key>CFBundleShortVersionString</key><string>$VER</string>
<key>CFBundleVersion</key><string>$VER</string>
<key>LSMinimumSystemVersion</key><string>10.15</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
P
ls -la "$B/Contents/MacOS"
