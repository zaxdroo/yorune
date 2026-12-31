#!/usr/bin/env bash
# Compiles yorune_own_26_71.c into the flat blob that patch_yorune_26_71.py places at .cgui + 0x60000.
set -e
cd "$(dirname "$0")"
t=$(mktemp -d)
printf '%s\n' 'ENTRY(own_entry_table)' 'SECTIONS {' '  . = 0x180488000;' \
  '  .text : { *(.text.entry) *(.text*) *(.rodata*) *(.rdata) *(.data*) *(.bss*) *(COMMON) }' \
  '  _own_end = .;' '  ASSERT(_own_end <= 0x180498000, "your own modules do not fit")' '  /DISCARD/ : { *(.pdata*) *(.xdata*) *(.eh_frame*) *(.comment*) *(.rdata$zzz*) *(.reloc*) } }' > "$t/own.ld"
gcc -Os -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -fno-stack-protector -fno-exceptions \
    -fno-jump-tables -fno-ident -fno-asynchronous-unwind-tables -fno-unwind-tables -mno-stack-arg-probe -Wall -Wno-unused-function \
    -c yorune_own_26_71.c -o "$t/own.o"
if objdump -r "$t/own.o" | grep -q ADDR64; then echo "absolute addresses in the code: they are wrong once the client is loaded elsewhere"; exit 1; fi
ld -T "$t/own.ld" -o "$t/own.exe" "$t/own.o"
objcopy -O binary -j .text "$t/own.exe" yorune_own_26_71.bin
echo "blob $(stat -c %s yorune_own_26_71.bin) bytes, ends at $(nm "$t/own.exe" | awk '$3=="_own_end"{print $1}')"
rm -rf "$t"
