#!/bin/bash
# Uses both Mac plugins in the small hosts, at the same time, without installing them: bash tests/mac.sh <folder for what it makes>
cd "$(dirname "$0")/.."; O="$1"; mkdir -p "$O"/{vst3,au} "$O"/kits/{vst3,au}; O=$(cd "$O" && pwd)
xcrun clang++ -std=c++17 -O1 -w -DRELEASE=1 -Ithird/vst3sdk tests/mac-host.cpp -framework AppKit -framework WebKit -o "$O/mac-host" & a=$!
xcrun clang++ -std=c++17 -O1 -w -fobjc-arc tests/mac-au.mm -framework AppKit -framework WebKit -framework AudioToolbox -framework QuartzCore -o "$O/mac-au" & b=$!; wait $a && wait $b || exit 1
(for i in 1 2 3; do ANTINODE_FOLDER="$O/kits/au$i" "$O/mac-au" build/out/Antinode.component "$O/au" > /dev/null 2>&1; done) &
for m in 1 2 3; do (ANTINODE_FOLDER="$O/kits/try$m" MODE=1 "$O/mac-host" build/out/Antinode.vst3/Contents/MacOS/Antinode "$O/vst3" 2>&1 | grep "LOST\|RESULT"); done; exit 0
