#!/usr/bin/env bash
# Compiles yorune_extras_26_71.c into the flat blob that patch_yorune_26_71.py places at .cgui + 0x29000.
set -e
cd "$(dirname "$0")"
t=$(mktemp -d)
printf '%s\n' 'ENTRY(extras_entry_table)' 'SECTIONS {' '  . = 0x180451000;' \
  '  .text : { *(.text.entry) *(.text*) *(.rodata*) *(.rdata) *(.data*) *(.bss*) *(COMMON) }' \
  '  _extras_end = .;' '  /DISCARD/ : { *(.pdata*) *(.xdata*) *(.eh_frame*) *(.comment*) *(.rdata$zzz*) *(.reloc*) } }' > "$t/extras.ld"
gcc -Os -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -fno-stack-protector -fno-exceptions \
    -fno-jump-tables -fno-ident -fno-asynchronous-unwind-tables -fno-unwind-tables -mno-stack-arg-probe -Wall \
    -c yorune_extras_26_71.c -o "$t/extras.o"
ld -T "$t/extras.ld" -o "$t/extras.exe" "$t/extras.o"
objcopy -O binary -j .text "$t/extras.exe" yorune_extras_26_71.bin
echo "blob $(stat -c %s yorune_extras_26_71.bin) bytes, ends at $(nm "$t/extras.exe" | awk '$3=="_extras_end"{print $1}')"
rm -rf "$t"
