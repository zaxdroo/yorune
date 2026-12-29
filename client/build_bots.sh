#!/usr/bin/env bash
# Compiles yorune_bots_26_71.c into the flat blob that patch_yorune_26_71.py places at .cgui + 0x40000.
set -e
cd "$(dirname "$0")"
t=$(mktemp -d)
printf '%s\n' 'ENTRY(bots_entry_table)' 'SECTIONS {' '  . = 0x180468000;' \
  '  .text : { *(.text.entry) *(.text*) *(.rodata*) *(.rdata) *(.data*) *(.bss*) *(COMMON) }' \
  '  _bots_end = .;' '  ASSERT(_bots_end <= 0x180488000, "the bots do not fit")' '  /DISCARD/ : { *(.pdata*) *(.xdata*) *(.eh_frame*) *(.comment*) *(.rdata$zzz*) *(.reloc*) } }' > "$t/bots.ld"
gcc -Os -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -fno-stack-protector -fno-exceptions \
    -fno-jump-tables -fno-ident -fno-asynchronous-unwind-tables -fno-unwind-tables -mno-stack-arg-probe -Wall -Wno-unused-function \
    -c yorune_bots_26_71.c -o "$t/bots.o"
ld -T "$t/bots.ld" -o "$t/bots.exe" "$t/bots.o"
objcopy -O binary -j .text "$t/bots.exe" yorune_bots_26_71.bin
echo "blob $(stat -c %s yorune_bots_26_71.bin) bytes, ends at $(nm "$t/bots.exe" | awk '$3=="_bots_end"{print $1}')"
rm -rf "$t"
