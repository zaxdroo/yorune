#!/usr/bin/env bash
# Compiles the in-game menu into the flat blob that patch_yorune_26_71.py embeds.
set -e
cd "$(dirname "$0")"
t=$(mktemp -d)
flags="-Os -ffreestanding -fno-stack-protector -fno-exceptions -fno-jump-tables -fno-ident -fno-asynchronous-unwind-tables -fno-unwind-tables -mno-stack-arg-probe -Wall -Wno-unused-function"
gcc $MENU_FLAGS $flags -DSEED_APART -c clickgui_sidebar_26_71.c -o "$t/menu.o"
gcc $flags -fno-builtin -fno-tree-loop-distribute-patterns -DSEED_PAGE -x c -c seedmenu_26_71.h -o "$t/seed.o"      # the Seed tab: an object of its own, in its own place
if objdump -r "$t/menu.o" "$t/seed.o" | grep -q ADDR64; then echo "absolute addresses in the menu: they are wrong once the client is loaded elsewhere"; exit 1; fi
ld -T cgui.ld -o "$t/menu.exe" "$t/menu.o" "$t/seed.o" 2>&1 | grep -v "stripping non-representable" || true; [ -f "$t/menu.exe" ]
objcopy -O binary -j .text -j .rdata -j .data "$t/menu.exe" "${MENU_OUT:-clickgui_sidebar_26_71.bin}"
echo "blob $(stat -c %s "${MENU_OUT:-clickgui_sidebar_26_71.bin}") bytes, ends at $(nm "$t/menu.exe" | awk '$3=="_cgui_end"{print $1}'), the Seed tab at $(nm "$t/menu.exe" | awk '$3=="_seed_end"{print $1}')"
far="${MENU_OUT:-clickgui_sidebar_26_71.bin}"; objcopy -O binary -j .far "$t/menu.exe" "${far%.bin}_art.bin"; objcopy -O binary -j .seed "$t/menu.exe" "${far%.bin}_seed.bin"
[ -n "$MENU_FLAGS" ] && nm "$t/menu.exe" | grep g_title_log
rm -rf "$t"
