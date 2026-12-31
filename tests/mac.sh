#!/bin/bash
# Uses both Mac plugins in the small hosts, at the same time, without installing them: bash tests/mac.sh <folder for what it makes>
cd "$(dirname "$0")/.."; O="$1"; mkdir -p "$O"/{vst3,au} "$O"/kits/{vst3,au}; O=$(cd "$O" && pwd)
xcrun clang++ -std=c++17 -O1 -w -DRELEASE=1 -Ithird/vst3sdk tests/mac-host.cpp -framework AppKit -framework WebKit -o "$O/mac-host" & a=$!
xcrun clang++ -std=c++17 -O1 -w -fobjc-arc tests/mac-au.mm -framework AppKit -framework WebKit -framework AudioToolbox -framework QuartzCore -o "$O/mac-au" & b=$!; wait $a && wait $b || exit 1
for i in 1 2 3 4 5; do
  ANTINODE_FOLDER="$O/kits/au$i" "$O/mac-au" build/out/Antinode.component "$O/au" > "$O/au$i.txt" 2>&1 & b=$!; ANTINODE_FOLDER="$O/kits/try$i" "$O/mac-host" build/out/Antinode.vst3/Contents/MacOS/Antinode "$O/vst3" > "$O/try$i.txt" 2>&1 & a=$!; wait $a; wait $b; echo "ROUND $i vst3: $(tail -1 "$O/try$i.txt"), au: $(tail -1 "$O/au$i.txt")"; grep -a "BAD\|  after" "$O/try$i.txt" "$O/au$i.txt" | sed "s|$O/|FOUND |"
done; exit 0
