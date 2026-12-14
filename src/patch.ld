/* Code caves in the USA v1.1 update. The plugin-visible .text size must not change. */
MEMORY
{
    tail (rx) : ORIGIN = 0x00DEC734, LENGTH = 0x8CC   /* padding after .text */
}
SECTIONS
{
    .text : { *(.text*) *(.rodata*) } > tail
    /DISCARD/ : { *(.comment) *(.ARM.*) *(.note*) }
}
ENTRY(camera_input)
