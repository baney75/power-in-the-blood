/* The first bytes of the unpacked program. boot.S jumps here with the amount of memory in eax. */
  .section .entry, "ax"
  .globl entry, restart, on_key, on_fault, on_other
entry:
  movl %eax, %ebp
  movl $bss_start, %edi
  movl $bss_end, %ecx
  subl %edi, %ecx
  xorl %eax, %eax
  cld
  rep stosb
  movl %ebp, kept
  /* If a program error ever happens, begin again rather than stop. */
restart:
  cli
  cld
  movl $0x90000, %esp
  xorl %ebp, %ebp
  fninit
  pushl kept
  call begin
on_fault:
  jmp restart
on_other:
  iret
on_key:
  pushal
  cld
  call key_came
  popal
  iret
  .data
kept: .long 0
