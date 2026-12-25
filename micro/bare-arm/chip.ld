/* 2 MB of flash and as little memory as it runs in. Change these for your chip. */
MEMORY {
  flash (rx) : ORIGIN = 0x00000000, LENGTH = 2M
  ram (rw) : ORIGIN = 0x20000000, LENGTH = 8K
}
ENTRY(start)
SECTIONS {
  .text : { KEEP(*(.vectors)) *(.text .text.*) *(.rodata .rodata.*) . = ALIGN(4); } > flash
  /DISCARD/ : { *(.ARM.exidx* .ARM.extab* .comment) }
  .data : { data_start = .; *(.data .data.*) . = ALIGN(4); data_end = .; } > ram AT > flash
  data_from = LOADADDR(.data);
  .bss (NOLOAD) : { bss_start = .; *(.bss .bss.* COMMON) . = ALIGN(4); bss_end = .; } > ram
  stack_top = ORIGIN(ram) + LENGTH(ram);
  ASSERT(stack_top - bss_end >= 2048, "too little memory left for the stack")
}
