/* CKS32F103RET6 application memory window inferred from the B6neo v2.17 image. */
ENTRY(Reset_Handler)

MEMORY
{
    /* Application pages 24-251. See docs/flash-memory-map.md for the reserved pages. */
    FLASH (rx)  : ORIGIN = 0x0800C000, LENGTH = 0x0807E000 - 0x0800C000

    /* Keep the SRAM window bounded by the stock initial MSP. */
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 0x2000EF58 - 0x20000000
}

__stack_top = ORIGIN(RAM) + LENGTH(RAM);
PROVIDE(__app_stack_reserve = 3K);
__stack_limit = __stack_top - __app_stack_reserve;

SECTIONS
{
    .isr_vector ORIGIN(FLASH) :
    {
        KEEP(*(.isr_vector))
    } > FLASH

    .text :
    {
        *(.text .text.*)
        *(.rodata .rodata.*)
        . = ALIGN(4);
    } > FLASH

    .ARM.extab :
    {
        *(.ARM.extab .ARM.extab.*)
    } > FLASH

    .ARM.exidx :
    {
        __exidx_start = .;
        *(.ARM.exidx .ARM.exidx.*)
        __exidx_end = .;
    } > FLASH

    .data : ALIGN(4)
    {
        __data_start = .;
        *(.data .data.*)
        . = ALIGN(4);
        __data_end = .;
    } > RAM AT > FLASH
    __data_load = LOADADDR(.data);

    .bss (NOLOAD) : ALIGN(4)
    {
        __bss_start = .;
        *(.bss .bss.*)
        *(COMMON)
        . = ALIGN(4);
        __bss_end = .;
    } > RAM AT > RAM

    __heap_start = ALIGN(__bss_end, 8);
}

ASSERT(ORIGIN(FLASH) == 0x0800C000, "Application flash must start after the bootloader")
ASSERT(ORIGIN(FLASH) + LENGTH(FLASH) <= 0x0807E000, "Application flash overlaps persistent pages")
ASSERT((LENGTH(FLASH) & 0x7FF) == 0, "Application flash must end on an erase-page boundary")
ASSERT((ADDR(.isr_vector) & 0x1FF) == 0, "Vector table must be 512-byte aligned")
ASSERT(SIZEOF(.isr_vector) == 76 * 4, "Expected 16 core vectors and 60 STM32F103xE IRQ vectors")
ASSERT((__stack_top & 7) == 0, "Initial stack must be 8-byte aligned")
ASSERT(__heap_start <= __stack_limit, "Static data overlaps the application stack reserve")
