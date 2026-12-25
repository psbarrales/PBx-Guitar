/* Locations are part of the checked Z1.1.0t map, not free-space guesses. */
OUTPUT_ARCH(nds32)
ENTRY(pbx_wire_draw)
pbxf_draw = 0x1a5554;
pbx_original_gif_source = 0x38278;
pbx_native_image_source = 0x3dce0;
SECTIONS {
    . = 0x1717e0;
    .text : {
        KEEP(*(.text.pbx_wire_draw))
        KEEP(*(.text.pbx_boot_source))
        . = ALIGN(4);
    }
    .forbidden : { *(.text .text.* .rodata* .data* .sdata* .sbss* .bss* COMMON) }
    ASSERT(SIZEOF(.forbidden) == 0, "unexpected code or data")
    ASSERT(SIZEOF(.text) <= 512, "display fix unexpectedly large")
    ASSERT(ADDR(.text) + SIZEOF(.text) <= 0x175d00, "SDK B tail ceiling")
}
