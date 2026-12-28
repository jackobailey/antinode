#!/bin/bash
# Uses both Mac plugins in the small hosts, at the same time, without installing them: bash tests/mac.sh <folder for what it makes>
cd "$(dirname "$0")/.."; O="$1"; mkdir -p "$O"/{vst3,au} "$O"/kits/{vst3,au}; O=$(cd "$O" && pwd)
xcrun clang++ -std=c++17 -O1 -w -fobjc-arc -DRELEASE=1 -Ithird/vst3sdk -x objective-c++ tests/mac-host.cpp -framework AppKit -framework WebKit -o "$O/mac-host" & a=$!
xcrun clang++ -std=c++17 -O1 -w -fobjc-arc tests/mac-au.mm -framework AppKit -framework WebKit -framework AudioToolbox -framework QuartzCore -o "$O/mac-au" & b=$!; wait $a && wait $b || exit 1
ANTINODE_FOLDER="$O/kits/vst3" "$O/mac-host" build/out/Antinode.vst3/Contents/MacOS/Antinode "$O/vst3" > "$O/vst3.txt" 2>&1 & a=$!
ANTINODE_FOLDER="$O/kits/au" "$O/mac-au" build/out/Antinode.component "$O/au" > "$O/au.txt" 2>&1 & b=$!
bad=0; wait $a || bad=1; wait $b || bad=1; for t in vst3 au; do grep -a BAD "$O/$t.txt"; echo "$t: $(tail -1 "$O/$t.txt")"; done; exit $bad
