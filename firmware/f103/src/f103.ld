ENTRY(reset)
MEMORY {
 FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 16K
 RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 6K
}
SECTIONS {
 .text : { KEEP(*(.vectors)) *(.text*) *(.rodata*) . = ALIGN(4); } >FLASH
 .data : { _data = .; *(.data*) . = ALIGN(4); _edata = .; } >RAM AT>FLASH
 _load = LOADADDR(.data);
 .bss (NOLOAD) : { _bss = .; *(.bss*) *(COMMON) . = ALIGN(4); _end = .; } >RAM
 _stack = ORIGIN(RAM) + LENGTH(RAM);
 ASSERT(_stack - _end >= 2048, "stack under 2K")
 /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) }
}
