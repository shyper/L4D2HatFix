ENTRY(hatfix_entry_bridge)
SECTIONS
{
    . = 0x91601000;
    .text : { *(.text .text.*) }
    . = ALIGN(0x1000);
    .rodata : { *(.rodata .rodata.* .srodata .srodata.*) }
    . = ALIGN(0x1000);
    .data : { *(.data .data.* .sdata .sdata.* .got .got.*) }
    .bss (NOLOAD) : { *(.bss .bss.* .sbss .sbss.* COMMON) }
    .xsdk.imports 0 : { KEEP(*(.xsdk.imports)) }
    .xsdk.exports 0 : { KEEP(*(.xsdk.exports)) }
    /DISCARD/ : { *(.comment .note* .eh_frame .eh_frame_hdr) }
}
