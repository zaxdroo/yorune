#!/usr/bin/env bash
# Compiles yorune_bots_26_71.c into the flat blob that patch_yorune_26_71.py places at .cgui + 0x78000.
set -e
cd "$(dirname "$0")"
t=$(mktemp -d)
printf '%s\n' 'ENTRY(bots_entry_table)' 'SECTIONS {' '  . = 0x1804A0000;' \
  '  .text : { *(.text.entry) *(.text*) *(.rodata*) *(.rdata) *(.data*) *(.bss*) *(COMMON) }' \
  '  _bots_end = .;' '  ASSERT(_bots_end <= 0x1804D0000, "the bots do not fit")' '  /DISCARD/ : { *(.pdata*) *(.xdata*) *(.eh_frame*) *(.comment*) *(.rdata$zzz*) *(.reloc*) } }' > "$t/bots.ld"
gcc -Os -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -fno-stack-protector -fno-exceptions \
    -fno-jump-tables -fno-ident -fno-asynchronous-unwind-tables -fno-unwind-tables -mno-stack-arg-probe -Wall -Wno-unused-function \
    -c yorune_bots_26_71.c -o "$t/bots.o"
if objdump -r "$t/bots.o" | grep -q ADDR64; then echo "absolute addresses in the code: they are wrong once the client is loaded elsewhere"; exit 1; fi
ld -T "$t/bots.ld" -o "$t/bots.exe" "$t/bots.o"
objcopy -O binary -j .text "$t/bots.exe" yorune_bots_26_71.bin
echo "blob $(stat -c %s yorune_bots_26_71.bin) bytes, ends at $(nm "$t/bots.exe" | awk '$3=="_bots_end"{print $1}')"
rm -rf "$t"
