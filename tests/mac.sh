#!/bin/bash
# Uses both Mac plugins in the small hosts, at the same time, without installing them: bash tests/mac.sh <folder for what it makes>
cd "$(dirname "$0")/.."; O="$1"; mkdir -p "$O"/{vst3,au} "$O"/kits/{vst3,au}; O=$(cd "$O" && pwd)
xcrun clang++ -std=c++17 -O1 -w -DRELEASE=1 -Ithird/vst3sdk tests/mac-host.cpp -framework AppKit -framework WebKit -o "$O/mac-host" & a=$!
xcrun clang++ -std=c++17 -O1 -w -fobjc-arc tests/mac-au.mm -framework AppKit -framework WebKit -framework AudioToolbox -framework QuartzCore -o "$O/mac-au" & b=$!; wait $a && wait $b || exit 1
xcrun clang++ -std=c++17 -O1 -w -ffp-contract=off -fno-math-errno -fno-strict-aliasing -DRELEASE=1 -Ithird/vst3sdk tests/vst.cpp plugin/{vst,desk,store,page}.cpp engine/*.cpp -o "$O/vst" && "$O/vst" > "$O/awkward.txt" 2>&1 & v=$!
ANTINODE_FOLDER="$O/kits/vst3" "$O/mac-host" build/out/Antinode.vst3/Contents/MacOS/Antinode "$O/vst3" > "$O/vst3.txt" 2>&1 & a=$!
ANTINODE_FOLDER="$O/kits/au" "$O/mac-au" build/out/Antinode.component "$O/au" > "$O/au.txt" 2>&1 & b=$!
bad=0; wait $a || bad=1; wait $b || bad=1; wait $v || bad=1; for t in vst3 au awkward; do grep -a BAD "$O/$t.txt"; echo "$t: $(tail -1 "$O/$t.txt")"; done; exit $bad
