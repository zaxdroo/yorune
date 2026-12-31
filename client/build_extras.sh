#!/usr/bin/env bash
# Compiles yorune_extras_26_71.c into the flat blob that patch_yorune_26_71.py places at .cgui + 0x34000.
set -e
cd "$(dirname "$0")"
t=$(mktemp -d)
printf '%s\n' 'ENTRY(extras_entry_table)' 'SECTIONS {' '  . = 0x18045C000;' \
  '  .text : { *(.text.entry) *(.text*) *(.rodata*) *(.rdata) *(.data*) *(.bss*) *(COMMON) }' \
  '  _extras_end = .;' '  ASSERT(_extras_end <= 0x180468000, "the extra modules do not fit")' '  /DISCARD/ : { *(.pdata*) *(.xdata*) *(.eh_frame*) *(.comment*) *(.rdata$zzz*) *(.reloc*) } }' > "$t/extras.ld"
gcc -Os -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -fno-stack-protector -fno-exceptions \
    -fno-jump-tables -fno-ident -fno-asynchronous-unwind-tables -fno-unwind-tables -mno-stack-arg-probe -Wall -Wno-unused-function \
    -c yorune_extras_26_71.c -o "$t/extras.o"
if objdump -r "$t/extras.o" | grep -q ADDR64; then echo "absolute addresses in the code: they are wrong once the client is loaded elsewhere"; exit 1; fi
ld -T "$t/extras.ld" -o "$t/extras.exe" "$t/extras.o"
objcopy -O binary -j .text "$t/extras.exe" yorune_extras_26_71.bin
echo "blob $(stat -c %s yorune_extras_26_71.bin) bytes, ends at $(nm "$t/extras.exe" | awk '$3=="_extras_end"{print $1}')"
rm -rf "$t"
