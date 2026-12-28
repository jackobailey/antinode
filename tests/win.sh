#!/bin/bash
# Tries the Windows version without Windows, under Wine: bash tests/win.sh "<zig command>" <folder build-win.sh wrote to> <host program and kits from tests/run.sh> "<command that runs a Windows program>"
# The web view is a stand-in (tests/win-page.c): what this cannot show is how the real one looks and feels.
cd "$(dirname "$0")/.."; ZIG="$1"; OUT="$2"; RUN="$3"; WINE="$4";
bash tests/win-build.sh "$ZIG" "$OUT"
OUT=$(realpath "$OUT"); RUN=$(realpath "$RUN"); cd "$OUT/t"; bad=0; jobs=()
sound() { $WINE ./$2.exe $3 > $1.txt 2>&1 && echo "$1: $(tail -1 $1.txt)" || { echo "$1: BAD"; tail -4 $1.txt; return 1; }; }
# window <name> <folder> <what the web view is like> <what to do> <what must be said, in this order, a line each>
window() { mkdir -p w-$1; (cd w-$1; printf "$4" | XTRA="$3" xvfb-run -a $WINE ../host.exe "Z:$OUT/$2/Antinode.vst3" 2>&1 | tr -d '\r' > said.txt; printf '%s\n' "$5" > must.txt; python3 -I -c "
said=[l.rstrip('\n') for l in open('said.txt',errors='replace')]; i=0; lost=None
for m in open('must.txt').read().split('\n'):
    if not m: continue
    while i<len(said) and not said[i].startswith(m): i+=1
    if i==len(said): lost=m; break
    i+=1
bad=[l for l in said if l.startswith('BAD')]; print('$1: all well' if not lost and not bad else '$1: BAD '+str(lost or bad)); raise SystemExit(bool(lost or bad))"); }
sound models models "Z:$RUN/models.txt" & jobs+=($!); sound kits-48k kits "Z:$RUN/a" & jobs+=($!); sound kits-44k kits "Z:$RUN/b" & jobs+=($!); sound desk desk "" & jobs+=($!)
window missing fake "FAKE=missing" 'sleep 0.3\nshot picture.bmp\nplay 36 0.3\nclose\nquit\n' "open 964x568
shot
loud 0.
closed, 0 left
gone, 0 left" & jobs+=($!)
window late fake "FAKE=slow" 'sleep 0.3\nclose\nsleep 1.2\nheld\nopen\nsleep 0.2\nquit\n' "open 964x568
closed, 0 left
page: closed
held 0
open 964x568
closed, 0 left
page: closed
gone, 0 left" & jobs+=($!)
window hurry fake "" 'close\nopen\nclose\nopen\nsleep 0.05\nclose\nopen\nsleep 0.1\nclose\nopen\nsleep 0.4\nheld\nclose\nsleep 0.5\nheld\nquit\n' "page: given
held 2, as asked 1
closed, 0 left
held 0
gone, 0 left" & jobs+=($!)
window noloader none "" 'sleep 0.3\nshot picture.bmp\nclose\nquit\n' "open 964x568
shot
closed, 0 left
gone, 0 left" & jobs+=($!)
for j in "${jobs[@]}"; do wait $j || bad=1; done
# on its own, because only one window at a time can be in front and have the keyboard
window use fake "" 'sleep 0.6\nheld\nturn 101 0.7\nget 101\nsave\npage {"t":"size","w":560,"h":568}\nsleep 0.1\nscale 1.5\npage {"t":"size","w":964,"h":568}\nfront\ngrab\nfocus\nbounce\npage {"t":"type","on":true}\ngrab\nfocus\npage rest\nfocus\npage {"t":"type","on":false}\nfocus\nplay 36 0.4\nclose\nheld\nopen\nsleep 0.6\ndie\nheld\nclose\nheld\nquit\n' "page: given
held 2, as asked 1
is 0.700000
saved
resize 560x568
page: scale 1.50
resize 840x852
resize 1446x852
front yes
grabbed
focus host
bounced 1
page: takes the keyboard
grabbed
focus plugin
focus plugin
focus host
loud 0.
page: closed
closed, 0 left
held 0
open 964x568
page: given
page: closed
held 0
closed, 0 left
held 0
gone, 0 left" || bad=1; exit $bad
