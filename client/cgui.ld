ENTRY(cgui_entry_table)
/* places inside the original client that the HUD hooks jump back to */
dll_client_instance  = 0x1803ba1d0;
dll_watermark_done   = 0x180053d5f;
dll_watermark_resume = 0x1800531b4;
dll_set_ctx          = 0x18000b3b0;
dll_orig_render_screen = 0x1803b8450;
dll_nineslice_hook   = 0x180058830;
dll_popups_done      = 0x180055038;
dll_popups_resume    = 0x1800543c4;
bots_seed            = 0x1804F0018;      /* yorune_bots_26_71.c, its fourth entry */
bots_build           = 0x1804F0020;      /* ... and its fifth */
SECTIONS
{
    . = 0x180428000;
    .text : { *(.entry) *menu.o(.text*) }
    .rdata ALIGN(16) : { *menu.o(.rodata*) *menu.o(.rdata*) }
    .data ALIGN(16) : { *menu.o(.data*) }
    .bss ALIGN(16) : { *menu.o(.bss*) *menu.o(COMMON) }
    _cgui_end = .;
    ASSERT(_cgui_end <= 0x18045C000, "the menu reaches the extra modules")
    /* the drawings for the Tab UI: a block of their own behind your own modules (build_menu.sh makes a second file) */
    . = 0x180498000;
    .far : { *(.far*) }
    _far_end = .;
    ASSERT(_far_end <= 0x1804A0000, "the drawings do not fit")
    /* the Seed tab (seedmenu_26_71.h) and the words in eight languages: behind the bots */
    . = 0x1804D0000;
    .seed : { *seed.o(.text*) *seed.o(.rdata* .rodata*) *seed.o(.data*) *seed.o(.bss* COMMON) *(.seedw*) BYTE(0) }
    _seed_end = .;
    ASSERT(_seed_end <= 0x1804F0000, "the Seed tab does not fit")
    /DISCARD/ : {
        *(.pdata*)
        *(.xdata*)
        *(.eh_frame*)
        *(.comment*)
        *(.note*)
        *(.rdata$zzz*)
        *(.reloc*)
    }
}
