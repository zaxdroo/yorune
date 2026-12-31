#!/usr/bin/env bash
# Compiles yorune_fix_26_71.c into the flat blob that patch_yorune_26_71.py places at .hbext + 0xAD00.
set -e
cd "$(dirname "$0")"
t=$(mktemp -d)
printf '%s\n' 'ENTRY(fix_entry_table)' 'SECTIONS {' '  . = 0x180426D00;' \
  '  .text : { *(.text.entry) *(.text*) *(.rodata*) *(.rdata) *(.data*) *(.bss*) *(COMMON) }' \
  '  _fix_end = .;' '  /DISCARD/ : { *(.pdata*) *(.xdata*) *(.eh_frame*) *(.comment*) *(.rdata$zzz*) *(.reloc*) } }' > "$t/fix.ld"
gcc -Os -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -fno-stack-protector -fno-exceptions \
    -fno-jump-tables -fno-ident -fno-asynchronous-unwind-tables -fno-unwind-tables -mno-stack-arg-probe -Wall \
    -c yorune_fix_26_71.c -o "$t/fix.o"
if objdump -r "$t/fix.o" | grep -q ADDR64; then echo "absolute addresses in the code: they are wrong once the client is loaded elsewhere"; exit 1; fi
ld -T "$t/fix.ld" -o "$t/fix.exe" "$t/fix.o"
objcopy -O binary -j .text "$t/fix.exe" yorune_fix_26_71.bin
echo "blob $(stat -c %s yorune_fix_26_71.bin) bytes, ends at $(nm "$t/fix.exe" | awk '$3=="_fix_end"{print $1}')"
rm -rf "$t"
