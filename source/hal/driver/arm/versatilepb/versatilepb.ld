/* Linker script for ARM926EJ-S QEMU VersatilePB */

ENTRY(_start)

SECTIONS
{
    . = 0x00010000;

    .text :
    {
        PROVIDE(_stext = .);
        KEEP(*(.vectors))
        *(.text*)
        *(.rodata*)
        KEEP(*(.init))
        KEEP(*(.fini))
    }

    .ARM.extab :
    {
        *(.ARM.extab* .gnu.linkonce.armextab.*)
    }

    .ARM.exidx :
    {
        __exidx_start = .;
        *(.ARM.exidx* .gnu.linkonce.armexidx.*)
        __exidx_end = .;
    }

    . = ALIGN(4);
    __etext = .;
    PROVIDE(_etext = __etext);

    __data_load__ = .;
    .data :
    {
        __data_start__ = .;
        *(.data*)
        . = ALIGN(4);
        PROVIDE_HIDDEN(__preinit_array_start = .);
        KEEP(*(.preinit_array))
        PROVIDE_HIDDEN(__preinit_array_end = .);
        PROVIDE_HIDDEN(__init_array_start = .);
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array*)))
        PROVIDE_HIDDEN(__init_array_end = .);
        PROVIDE_HIDDEN(__fini_array_start = .);
        KEEP(*(SORT_BY_INIT_PRIORITY(.fini_array*)))
        PROVIDE_HIDDEN(__fini_array_end = .);
        . = ALIGN(4);
        __data_end__ = .;
    }

    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        __bss_start__ = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        __bss_end__ = .;
    }

    . = ALIGN(8);
    PROVIDE(_end = .);
    PROVIDE(end = .);
    __heap_start__ = .;
    . += 0x10000;
    __HeapLimit = .;

    . = ALIGN(16);
    . += 0x4000;
    _stack_top = .;

    . += 0x2000;
    _irq_stack_top = .;
}
