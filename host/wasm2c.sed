# Two repairs to the C that wasm2c writes.
# On big-endian chips (-DWABT_BIG_ENDIAN=1) it keeps memory back to front, but copies and fills forget to.
1i\
#ifndef WABT_BIG_ENDIAN\
#define WABT_BIG_ENDIAN 0\
#endif\
#define PLACE(mem, at, n) ((mem)->data + (WABT_BIG_ENDIAN ? (mem)->size - (at) - (n) : (at)))
s/memset(mem->data + d, val, n)/memset(PLACE(mem, d, n), val, n)/
s/memmove(dest->data + dest_addr, src->data + src_addr, n)/memmove(PLACE(dest, dest_addr, n), PLACE(src, src_addr, n), n)/
# MIPS chips with no floating point can't hold a float the way it asks.
s/defined(__mips))$/defined(__mips)) \&\& !defined(__mips_soft_float)/
