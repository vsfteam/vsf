ENTRY(start)
MEMORY {
  FLASH (rx) : ORIGIN = 0x0, LENGTH = 64K
  RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 64K
}
SECTIONS {
  .text : { KEEP(*(.vectors)) *(.text*) *(.rodata*) } >FLASH
  .data : { *(.data*) } >RAM
  .bss (NOLOAD) : { *(.bss*) *(COMMON) } >RAM
}
