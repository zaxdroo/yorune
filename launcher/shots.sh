#!/usr/bin/env bash
# Photographs the launcher's screens with its own empty settings.  shots.sh <out.png> [update]
S=$(mktemp -d); mkdir -p $S/data $S/out; X="$(cd "$(dirname "$0")" && pwd)/target/shots/release/yorune-launcher.exe"
[ "$2" = pages ] && export YORUNE_SHOTS_PAGES=1 && mkdir -p $S/data/Yorune/Configs && cp "${3:-/dev/null}" $S/data/Yorune/Configs/default.conf
[ -n "$YORUNE_SHOTS_ME" ] && { mkdir -p $S/data/Yorune; cp -r "$YORUNE_SHOTS_ME"/. $S/data/Yorune/; }      # a folder with me.bin, MySkins, play_time.json
[ "$2" = locker ] && export YORUNE_SHOTS_LOCKER=1
[ "$2" = create ] && { export YORUNE_SHOTS_CREATE=1; cp "${3:-../Yorune_26_71.dll}" $S/Yorune_26_71.dll; }
[ "$2" = news ] && export YORUNE_SHOTS_NEWS=1
[ "$2" = update ] && export YORUNE_SHOTS_UPDATE=1
if [ "$2" = logs ]; then      # shots.sh <out.png> logs <folder with logs.txt, YoruneStandIn.exe and a .dll> <folder to copy the logs to>
  export YORUNE_SHOTS_LOGS=1; mkdir -p $S/data/Yorune; cp "$3/logs.txt" $S/data/Yorune/logs.txt; cp "$3"/Yorune_*.dll $S/
  # A stand-in game, started the way Windows does it so that its crash is written down, with the stand-in client beside the launcher.
  (sleep 3; LOCALAPPDATA="$(cygpath -w $S/data)" powershell -NoProfile -Command "Start-Process '$(cygpath -w "$3/YoruneStandIn.exe")'") &
fi
[ "$2" = wait ] && export YORUNE_SHOTS_WAIT=1 YORUNE_PRETEND_VERSION="$3"      # an older launcher that nobody touches
if [ "$2" = run ]; then      # shots.sh <out.png> run <game.exe> <version> <client.dll> <where to put the new client>
  export YORUNE_SHOTS_RUN=1 YORUNE_GAME="$3" YORUNE_GAME_VERSION="$4"; cp "$5" $S/Yorune_26_71.dll
fi
(cd $S && LOCALAPPDATA="$(cygpath -w $S/data)" YORUNE_SHOTS="$(cygpath -m $S/out)" timeout 110 "$X")
py - "$(cygpath -m $S/out)" "$1" <<'PY'
import sys,glob,re
from PIL import Image
ims=[]
for f in sorted(glob.glob(sys.argv[1]+"/*.rgba")):
    w,h=map(int,re.search(r"_(\d+)x(\d+)",f).groups()); ims.append(Image.frombytes("RGBA",(w,h),open(f,"rb").read()).convert("RGB"))
W=max(i.width for i in ims); H=max(i.height for i in ims); ims=ims[:20]; s=Image.new("RGB",(W*2,H*((len(ims)+1)//2)),"gray")
for k,i in enumerate(ims): s.paste(i,((k%2)*W,(k//2)*H))
s.save(sys.argv[2]); print(s.size)
PY
[ "$2" = run ] && { cat $S/data/Yorune/update_report.txt | head -${LINES_MAX:-14}; ls -la $S/data/Yorune/Builds; cp $S/data/Yorune/Builds/*.dll "$6"; tail -c 400 $S/data/Yorune/launcher.json; }
[ "$2" = logs ] && cp -r $S/data/Yorune/Logs "$4"
rm -rf $S
