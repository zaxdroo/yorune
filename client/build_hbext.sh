#!/usr/bin/env bash
# Builds hitbox_bow_ext_26_71.bin. These flags reproduce the earlier shipped blob byte for byte
# (apart from padding inside zeroed variables), so only edited code changes.
set -e
cd "$(dirname "$0")"
t=$(mktemp -d)
printf '%s\n' 'ENTRY(hbext_entry_table)' 'SECTIONS {' '  . = 0x18041C000;' \
  '  .text : { *(.text.entry) *(.text*) }' '  .rdata ALIGN(16) : { *(.rodata*) *(.rdata*) }' \
  '  .data ALIGN(16) : { *(.data*) }' '  .bss ALIGN(16) : { *(.bss*) *(COMMON) }' '  _hbext_end = .;' \
  '  /DISCARD/ : { *(.pdata*) *(.xdata*) *(.eh_frame*) *(.reloc*) } }' > "$t/hb.ld"
gcc -O2 -fno-tree-slp-vectorize -fno-jump-tables -ffreestanding -mno-stack-arg-probe \
    -fno-asynchronous-unwind-tables -c hitbox_bow_ext_26_71.c -o "$t/h.o"
if objdump -r "$t/h.o" | grep -q ADDR64; then echo "absolute addresses in the code: they are wrong once the client is loaded elsewhere"; exit 1; fi
ld -T "$t/hb.ld" -o "$t/h.exe" "$t/h.o"
objcopy -O binary -j .text -j .rdata -j .data "$t/h.exe" hitbox_bow_ext_26_71.bin
end=$(nm "$t/h.exe" | awk '$3=="_hbext_end"{print $1}')
truncate -s $((0x$end - 0x18041C000)) hitbox_bow_ext_26_71.bin    # zeroed variables live at the end
echo "blob $(stat -c %s hitbox_bow_ext_26_71.bin) bytes (must stay under $((0xAD00)))"
[ "$(stat -c %s hitbox_bow_ext_26_71.bin)" -le $((0xAD00)) ]
rm -rf "$t"
