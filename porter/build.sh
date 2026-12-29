#!/usr/bin/env bash
# Adds the clue file to the client, so the launcher can move it to other versions of Minecraft.
# Run it after patch_yorune_26_71.py, with the version of Minecraft installed that the client is made for.
#   bash build.sh [game.exe]
set -e
cd "$(dirname "$0")"
game="${1:-C:/XboxGames/Minecraft for Windows/Content/Minecraft.Windows.exe}"
client=../Yorune_26_71.dll; [ -f $client ] || client=../client/Yorune_26_71.dll
cargo build --release --quiet
python=$(command -v python || command -v py)
PYTHONIOENCODING=utf-8 "$python" -B tools/make_spec.py spec.json
./target/release/porter.exe make "$game" $client spec.json with_clues.dll | grep -v "sig\." || true
# on this very version the updater must give back the same client
./target/release/porter.exe find "$game" with_clues.dll > check.txt; tail -3 check.txt
grep -q "identical to the original: true" check.txt
mv with_clues.dll $client; rm -f check.txt
