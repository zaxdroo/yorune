#!/usr/bin/env bash
# Compiles the in-game menu into the flat blob that patch_yorune_26_71.py embeds.
set -e
cd "$(dirname "$0")"
t=$(mktemp -d)
gcc $MENU_FLAGS -Os -ffreestanding -fno-stack-protector -fno-exceptions -fno-jump-tables -fno-ident \
    -fno-asynchronous-unwind-tables -fno-unwind-tables -mno-stack-arg-probe -Wall -Wno-unused-function \
    -c clickgui_sidebar_26_71.c -o "$t/menu.o"
if objdump -r "$t/menu.o" | grep -q ADDR64; then echo "absolute addresses in the menu: they are wrong once the client is loaded elsewhere"; exit 1; fi
ld -T cgui.ld -o "$t/menu.exe" "$t/menu.o"
objcopy -O binary -j .text -j .rdata -j .data "$t/menu.exe" "${MENU_OUT:-clickgui_sidebar_26_71.bin}"
echo "blob $(stat -c %s "${MENU_OUT:-clickgui_sidebar_26_71.bin}") bytes, ends at $(nm "$t/menu.exe" | awk '$3=="_cgui_end"{print $1}')"
far="${MENU_OUT:-clickgui_sidebar_26_71.bin}"; objcopy -O binary -j .far "$t/menu.exe" "${far%.bin}_art.bin"
[ -n "$MENU_FLAGS" ] && nm "$t/menu.exe" | grep g_title_log
rm -rf "$t"
