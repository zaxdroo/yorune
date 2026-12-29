#!/usr/bin/env bash
# Tries the updater on scrambled copies of the game: everything moved, and some of the code changed.
# It must never give a wrong value; a few missing ones are fine.   bash test.sh [seed:percent ...]
cd "$(dirname "$0")"
game="C:/XboxGames/Minecraft for Windows/Content/Minecraft.Windows.exe"; T="$(cygpath -m "$(mktemp -d)")"
client=../Yorune_26_71.dll; [ -f $client ] || client=../client/Yorune_26_71.dll
cargo build --release --quiet --features scramble || exit 1
[ $# = 0 ] && set -- 1:0 2:10 3:25
for x in "$@"; do ./target/release/scramble.exe "$game" $client "$T/${x%%:*}.exe" "${x%%:*}" "${x##*:}" > "$T/${x%%:*}.txt" 2>&1 & done; wait
for x in "$@"; do echo "== $x% changed"; cat "$T/${x%%:*}.txt"; done
grep -L " 0 WRONG" "$T"/*.txt | grep -q . && echo FAILED || echo "no wrong values"
rm -rf "$T"
