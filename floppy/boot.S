/* Starts a PC from a floppy or a USB drive, with nothing else on it. The first sector loads the next
 * sixteen; they load the program above the first megabyte while John 3:16 is on the screen, then
 * leave real mode for good. Fields marked "filled in" are set by image.py. */
  .code16
  .globl _start
_start:
  jmp 1f
  nop
  /* What DOS, Windows and Macs read to know this is a 1.44 MB disk. */
  .ascii "POWER1.0"
  .word 512
  .byte 1
  .word 17
  .byte 2
  .word 224
  .word 2880
  .byte 0xF0
  .word 9
  .word 18
  .word 2
  .long 0
  .long 0
  .byte 0, 0, 0x29
  .long 0x03160316
  .ascii "HOLY BIBLE "
  .ascii "FAT12   "
1:
  cli
  xorw %ax, %ax
  movw %ax, %ds
  movw %ax, %es
  movw %ax, %ss
  movw $0x7C00, %sp
  sti
  cld
  ljmp $0, $2f
2:
  movb %dl, drive
  /* Ask how many sectors and heads there are; a floppy that won't say has 18 and 2. */
  pushw %es
  movb $8, %ah
  xorw %di, %di
  int $0x13
  popw %es
  jc 3f
  andw $63, %cx
  jz 3f
  movw %cx, sectors
  movzbw %dh, %dx
  incw %dx
  movw %dx, heads
3:
  /* A drive that takes plain sector numbers is read that way. */
  movb drive, %dl
  testb $0x80, %dl
  jz 4f
  movb $0x41, %ah
  movw $0x55AA, %bx
  int $0x13
  jc 4f
  cmpw $0xAA55, %bx
  jne 4f
  testb $1, %cl
  jz 4f
  movb $1, plain
4:
  movl $1, %eax
  movw $0x7E0, %di
5:
  movw $1, %cx
  call read
  jc bad
  incl %eax
  addw $0x20, %di
  cmpw $17, %ax
  jb 5b
  jmp second

/* Reads cx sectors from sector eax to di:0. Carry if it can't. Keeps every register but flags. */
  .globl read
read:
  pushal
  movw $6, tries
  movl %eax, lba
  movw %cx, count
  movw %di, seg
1:
  cmpb $0, plain
  jne 3f
  movl lba, %eax
  xorl %edx, %edx
  movzwl sectors, %ebx
  divl %ebx
  movw %dx, %cx
  incw %cx
  xorl %edx, %edx
  movzwl heads, %ebx
  divl %ebx
  movb %al, %ch
  shlb $6, %ah
  orb %ah, %cl
  movb %dl, %dh
  movb drive, %dl
  movw seg, %es
  xorw %bx, %bx
  movb count, %al
  movb $2, %ah
  int $0x13
  jmp 4f
3:
  movw $packet, %si
  movb drive, %dl
  movb $0x42, %ah
  int $0x13
4:
  jnc 5f
  xorw %ax, %ax
  movb drive, %dl
  int $0x13
  decw tries
  jnz 1b
  stc
5:
  pushw $0
  popw %es
  popal
  ret

bad:
  movw $sorry, %si
1:
  lodsb
  testb %al, %al
  jz 2f
  movw $7, %bx
  movb $14, %ah
  int $0x10
  jmp 1b
2:
  hlt
  jmp 2b

sorry: .asciz "\r\nThis disk can't be read. Try another copy."
packet: .byte 16, 0
count: .word 0
  .word 0
seg: .word 0
lba: .long 0, 0
tries: .word 0
sectors: .word 18
heads: .word 2
drive: .byte 0
plain: .byte 0
  .org 510
  .word 0xAA55

/* ---- The other sixteen sectors ---- */
  .globl raw_sectors, packed_sectors, packed_size, check
info: .ascii "INFO"
start_at: .long 0             /* filled in: where the program's file starts on the disk */
raw_sectors: .long 0          /* filled in: sectors of Bible, loaded in place at 1 MB */
packed_sectors: .long 0       /* filled in: sectors of packed program, loaded at 4 MB */
packed_size: .long 0          /* filled in */
check: .long 0                /* filled in: CRC-32 of all those sectors */

second:
  /* Text mode, no cursor, sixteen backgrounds, and the characters a Bible needs. */
  movw $3, %ax
  int $0x10
  movw $0x1003, %ax
  xorw %bx, %bx
  int $0x10
  movb $1, %ah
  movw $0x2000, %cx
  int $0x10
  movw $0x1100, %ax
  movw $0x1000, %bx
  movw $32, %cx
  movw $0x80, %dx
  movw $glyphs, %bp
  int $0x10
  movw $0x1100, %ax
  movw $0x1000, %bx
  movw $1, %cx
  movw $0xCD, %dx
  movw $thick, %bp
  int $0x10
  movw $cross, %si
1:
  lodsw                       /* column and row, then color, then the text */
  cmpw $0xFFFF, %ax
  je 2f
  movzbw %ah, %bx
  imulw $80, %bx, %bx
  movzbw %al, %ax
  addw %ax, %bx
  shlw $1, %bx
  lodsb
  movb %al, %ah
  movw $0xB800, %dx
  movw %dx, %es
  movw %bx, %di
3:
  lodsb
  testb %al, %al
  jz 1b
  stosw
  jmp 3b
2:
  xorw %ax, %ax
  movw %ax, %es

  movl raw_sectors, %eax
  addl packed_sectors, %eax
  movl %eax, total
  /* Memory above 1 MB, in KB. */
  xorw %cx, %cx
  xorw %dx, %dx
  movw $0xE801, %ax
  int $0x15
  jc 2f
  jcxz 1f
  movw %cx, %ax
  movw %dx, %bx
1:
  movzwl %ax, %eax
  movzwl %bx, %ebx
  shll $6, %ebx
  cmpl $0x3C00, %eax          /* memory past 16 MB counts only if there's no hole below it */
  jb 3f
  addl %ebx, %eax
  jmp 3f
2:
  movb $0x88, %ah
  int $0x15
  movzwl %ax, %eax
3:
  movl %eax, memory
  /* Too little, and there's nowhere to load it. */
  cmpl $6656, %eax
  jae load
  movw $0xB800, %dx
  movw %dx, %es
  movw $(21 * 160 + 26), %di
  movw $small, %si
  movb $15, %ah
1:
  lodsb
  testb %al, %al
  jz 2f
  stosw
  jmp 1b
2:
  hlt
  jmp 2b
load:
  movl done, %eax
  cmpl total, %eax
  jae loaded
  /* Up to the end of this track. */
  movl done, %eax
  addl start_at, %eax
  xorl %edx, %edx
  movzwl sectors, %ebx
  divl %ebx
  subl %edx, %ebx
  movl total, %ecx
  subl done, %ecx
  cmpl %ecx, %ebx
  ja 1f
  movl %ebx, %ecx
1:
  cmpl $32, %ecx
  jbe 1f
  movl $32, %ecx
1:
  /* The Bible and the packed program go to different places, so don't read across. */
  movl raw_sectors, %ebx
  subl done, %ebx
  jbe 1f
  cmpl %ecx, %ebx
  ja 1f
  movl %ebx, %ecx
1:
  movl done, %eax
  addl start_at, %eax
  movw $0x1000, %di
  call read
  jc bad
  movl done, %eax
  movl $0x100000, %edx
  cmpl raw_sectors, %eax
  jb 1f
  subl raw_sectors, %eax
  movl $0x400000, %edx
1:
  shll $9, %eax
  addl %edx, %eax
  movw %ax, to_low
  shrl $16, %eax
  movb %al, to_mid
  movb %ah, to_high
  addl %ecx, done
  shlw $8, %cx
  movw $table, %si
  movb $0x87, %ah
  int $0x15
  jc bad
  /* A line across the bottom shows how far it has come. */
  movl done, %eax
  imull $50, %eax, %eax
  xorl %edx, %edx
  divl total
  movw %ax, %cx
  testw %cx, %cx
  jz load
  movw $0xB800, %dx
  movw %dx, %es
  movw $(19 * 160 + 30), %di
  movw $0x06CD, %ax
  rep stosw
  xorw %ax, %ax
  movw %ax, %es
  jmp load

loaded:
  /* Stop the floppy's motor, since no interrupt will. */
  movw $0x3F2, %dx
  xorb %al, %al
  outb %al, %dx
  /* Address line 20, off since 1981 for programs that needed it so. */
  movw $0x2401, %ax
  int $0x15
  cli
  inb $0x92, %al
  testb $2, %al
  jnz 1f
  orb $2, %al
  andb $0xFE, %al
  outb %al, $0x92
1:
  lgdt gdt_at
  movl %cr0, %eax
  orl $1, %eax
  movl %eax, %cr0
  ljmp $8, $wide

  .code32
wide:
  movw $16, %ax
  movw %ax, %ds
  movw %ax, %es
  movw %ax, %ss
  movw %ax, %fs
  movw %ax, %gs
  movl $0x90000, %esp
  /* If the line is still off, 1 MB and 0 are the same place. Then the keyboard's chip turns it on. */
  movl $0x500, %esi
  movl $0x600500, %edi
  movl $0x12345678, (%esi)
  movl $0, (%edi)
  movl $0x700500, %edi
  movl $0, (%edi)
  cmpl $0x12345678, (%esi)
  je 5f
1: inb $0x64, %al
  testb $2, %al
  jnz 1b
  movb $0xD1, %al
  outb %al, $0x64
2: inb $0x64, %al
  testb $2, %al
  jnz 2b
  movb $0xDF, %al
  outb %al, $0x60
  movl $200000, %ecx
3: inb $0x64, %al
  loop 3b
5:
  call unpack
  movl memory, %eax
  jmp *%edx

  .globl memory
memory: .long 0
done: .long 0
total: .long 0
  .align 8
/* What the BIOS needs to move a block above 1 MB. */
table:
  .quad 0, 0
  .word 0xFFFF, 0
  .byte 1, 0x93, 0, 0
  .word 0xFFFF
to_low: .word 0
to_mid: .byte 0, 0x93, 0
to_high: .byte 0
  .quad 0, 0
gdt:
  .quad 0, 0x00CF9A000000FFFF, 0x00CF92000000FFFF
gdt_at:
  .word 23
  .long gdt

cross:
  .byte 38, 5, 4
  .asciz "\xDB\xDB\xDB\xDB"
  .byte 38, 6, 4
  .asciz "\xDB\xDB\xDB\xDB"
  .byte 34, 7, 4
  .asciz "\xDB\xDB\xDB\xDB\xDB\xDB\xDB\xDB\xDB\xDB\xDB\xDB"
  .byte 38, 8, 4
  .asciz "\xDB\xDB\xDB\xDB"
  .byte 38, 9, 4
  .asciz "\xDB\xDB\xDB\xDB"
  .byte 38, 10, 4
  .asciz "\xDB\xDB\xDB\xDB"
  .byte 38, 11, 4
  .asciz "\xDB\xDB\xDB\xDB"
  .byte 11, 14, 12
  .asciz "For God so loved the world that He gave His one and only"
  .byte 11, 15, 12
  .asciz "Son, that everyone who believes in Him shall not perish"
  .byte 11, 16, 12
  .asciz "but have eternal life."
  .byte 60, 16, 8
  .asciz "John 3:16"
  .byte 15, 19, 8
  .asciz "\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4\xC4"
  .word 0xFFFF
small: .asciz "This computer needs 8 MB of memory to open the Bible."
thick: .byte 0, 0, 0, 0, 0, 0, 0, 255, 255, 0, 0, 0, 0, 0, 0, 0
glyphs:
  .include "glyphs.inc"
