#!/bin/bash
# Makes Antinode.vst3 and Antinode.component, each for both kinds of Mac, with Xcode's tools: bash tools/xcode.sh
set -e; cd "$(dirname "$0")/.."; VER=$(cat VERSION); IFS=. read -r a b c <<< "$VER"; NUM=$((a * 65536 + b * 256 + c)); O=build/out; mkdir -p $O/o
FLAGS="-arch arm64 -arch x86_64 -mmacosx-version-min=10.15 -std=c++17 -O2 -fvisibility=hidden -fvisibility-inlines-hidden -ffp-contract=off -fno-math-errno -fno-strict-aliasing -DRELEASE=1 -Ithird/vst3sdk -w"
jobs=(); for f in engine/*.cpp plugin/{desk,store,page,pane-mac}.cpp; do xcrun clang++ $FLAGS -c "$f" -o "$O/o/$(basename "$f" .cpp).o" & jobs+=($!); done
xcrun clang++ $FLAGS "-DVERSION=\"$VER\"" -c plugin/vst.cpp -o $O/vst.o & jobs+=($!); xcrun clang++ $FLAGS -fobjc-arc -DOS_OBJECT_USE_OBJC=0 -c plugin/au.mm -o $O/au.o & jobs+=($!); for j in "${jobs[@]}"; do wait $j; done

bundle() { # name, its object, what else the list of facts says, frameworks...
  local B="$O/Antinode.$1" obj="$2" more="$3"; shift 3; rm -rf "$B"; mkdir -p "$B/Contents/MacOS" "$B/Contents/Resources"; xcrun clang++ -arch arm64 -arch x86_64 -mmacosx-version-min=10.15 -bundle -Wl,-dead_strip -Wl,-x $O/o/*.o "$obj" "$@" -o "$B/Contents/MacOS/Antinode"
  printf 'BNDL????' > "$B/Contents/PkgInfo"; cat LICENCES.txt > "$B/Contents/Resources/LICENCES.txt"; cat > "$B/Contents/Info.plist" <<P
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleDevelopmentRegion</key><string>en</string>
<key>CFBundleExecutable</key><string>Antinode</string>
<key>CFBundleIdentifier</key><string>audio.antinode.${B##*.}</string>
<key>CFBundleInfoDictionaryVersion</key><string>6.0</string>
<key>CFBundleName</key><string>Antinode</string>
<key>CFBundlePackageType</key><string>BNDL</string>
<key>CFBundleSignature</key><string>????</string>
<key>CFBundleShortVersionString</key><string>$VER</string>
<key>CFBundleVersion</key><string>$VER</string>
<key>LSMinimumSystemVersion</key><string>10.15</string>
<key>NSHighResolutionCapable</key><true/>
$more
</dict></plist>
P
  plutil -lint -s "$B/Contents/Info.plist"; codesign --force -s - "$B" 2>/dev/null; codesign --verify --strict "$B" && echo "$B: $(lipo -archs "$B/Contents/MacOS/Antinode")"
}
bundle vst3 $O/vst.o ""
bundle component $O/au.o "<key>AudioComponents</key><array><dict>
<key>type</key><string>aumu</string><key>subtype</key><string>drum</string><key>manufacturer</key><string>Antn</string>
<key>name</key><string>Antinode: Antinode</string><key>description</key><string>Drums and cymbals</string><key>version</key><integer>$NUM</integer><key>factoryFunction</key><string>AntinodeFactory</string>
<key>tags</key><array><string>Drums</string><string>Synthesizer</string></array>
<key>resourceUsage</key><dict><key>network.client</key><true/><key>temporary-exception.files.all.read-write</key><true/></dict>
</dict></array>" -framework AppKit -framework AudioToolbox -framework CoreAudio -framework Foundation
