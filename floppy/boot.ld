ENTRY(_start)
SECTIONS {
  . = 0x7C00;
  .all : { *boot.o(.text) *(.text .text.* .rodata .rodata.* .data .data.*) }
  /* Away from the code: writing beside running code is slow. */
  . = 0xC000;
  .bss (NOLOAD) : { *(.bss .bss.* COMMON) }
  /DISCARD/ : { *(.eh_frame .comment .note* .llvm*) }
}
