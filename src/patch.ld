/* Code caves in the USA v1.1 update. The plugin-visible .text size must not change. */
MEMORY
{
    tail (rx) : ORIGIN = 0x00DEC734, LENGTH = 0x8CC   /* padding after .text */
    /* Identical copies of library functions; menu/hooks.txt sends each one to a twin. */
    dup1 (rx) : ORIGIN = 0x00DC5B64, LENGTH = 0x65C
    dup2 (rx) : ORIGIN = 0x00DC66EC, LENGTH = 0x65C
    dup3 (rx) : ORIGIN = 0x00DCF31C, LENGTH = 0x65C
    dup4 (rx) : ORIGIN = 0x00DD9174, LENGTH = 0x65C
}
SECTIONS
{
    .cave1 : { *(.cave1.text) *(.cave1.rodata) } > dup1
    .cave2 : { *(.cave2.text) } > dup2
    .cave4 : { *(.cave4.text) } > dup4
    .cave3 : { *(.cave3.rodata) *menu_*(.rodata*) } > dup3
    .text  : { *(.text*) *(.rodata*) } > tail
    /DISCARD/ : { *(.comment) *(.ARM.*) *(.note*) }
}
ENTRY(camera_input)
