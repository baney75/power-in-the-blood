/* Checks what came off the disk and unpacks the program: an LZMA decoder with the settings image.py
 * packs with (lc 3, lp 0, pb 0). Runs once, from boot.S, in the first megabyte. */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

extern u32 raw_sectors, packed_sectors, packed_size, check;
#define BIBLE ((const u8 *)0x100000)
#define PACKED ((const u8 *)0x400000)

static const u8 *in;
static u32 range, code;
#define probs ((u16 *)0x20000)

static u32 bit(u16 *p) {
  u32 bound;
  if (range < 1u << 24) { range <<= 8; code = code << 8 | *in++; }
  bound = (range >> 11) * *p;
  if (code < bound) { range = bound; *p = (u16)(*p + ((2048 - *p) >> 5)); return 0; }
  range -= bound; code -= bound; *p = (u16)(*p - (*p >> 5));
  return 1;
}
static u32 tree(u16 *p, u32 bits) {
  u32 m = 1, i;
  for (i = 0; i < bits; i++) m = m << 1 | bit(p + m);
  return m - (1u << bits);
}
static u32 backward(u16 *p, u32 bits) {
  u32 m = 1, i, v = 0;
  for (i = 0; i < bits; i++) { u32 b = bit(p + m); m = m << 1 | b; v |= b << i; }
  return v;
}
/* choice, choice2, low[8], mid[8], high[256] */
static u32 length(u16 *p) {
  if (!bit(p)) return tree(p + 2, 3);
  if (!bit(p + 1)) return 8 + tree(p + 10, 3);
  return 16 + tree(p + 18, 8);
}

static u32 crc(u32 c, const u8 *p, u32 n) {
  static u32 t[16];
  u32 i, k;
  for (i = 0; i < 16; i++) { u32 v = i; for (k = 0; k < 4; k++) v = v >> 1 ^ (v & 1 ? 0xEDB88320u : 0); t[i] = v; }
  while (n--) { c ^= *p++; c = c >> 4 ^ t[c & 15]; c = c >> 4 ^ t[c & 15]; }
  return c;
}

/* Returns, in edx for boot.S, where the program starts. */
unsigned long long unpack(void) {
  enum { MATCH = 0, REP = 12, REP0 = 24, REP1 = 36, REP2 = 48, LONG = 60, SLOT = 72, SPEC = 328, ALIGN = 456, LEN = 472, REPLEN = 746, LIT = 1020, ALL = LIT + 0x300 * 8 };
  u8 *start = (u8 *)0x100000 + (raw_sectors << 9), *out = start;
  u32 state = 0, r0 = 1, r1 = 1, r2 = 1, r3 = 1, i;
  if (~crc(crc(~0u, BIBLE, raw_sectors << 9), PACKED, packed_sectors << 9) != check) {
    static const char sorry[] = "This disk is damaged. Please make a new copy.";
    volatile u16 *screen = (volatile u16 *)0xB8000 + 21 * 80 + 17;
    for (i = 0; sorry[i]; i++) screen[i] = (u16)(0x0F00 | sorry[i]);
    for (;;) __asm__ volatile("hlt");
  }
  for (i = 0; i < ALL; i++) probs[i] = 1024;
  in = PACKED + 1;
  range = ~0u;
  for (i = 0; i < 4; i++) code = code << 8 | *in++;
  for (;;) {
    u32 len;
    if (!bit(probs + MATCH + state)) {
      u16 *p = probs + LIT + 0x300 * (out > start ? out[-1] >> 5 : 0);
      u32 s = 1;
      if (state >= 7) {
        u32 m = out[-(int)r0];
        do {
          u32 mb = m >> 7 & 1, b;
          m <<= 1;
          b = bit(p + ((1 + mb) << 8) + s);
          s = s << 1 | b;
          if (mb != b) break;
        } while (s < 0x100);
      }
      while (s < 0x100) s = s << 1 | bit(p + s);
      *out++ = (u8)s;
      state = state < 4 ? 0 : state < 10 ? state - 3 : state - 6;
      continue;
    }
    if (bit(probs + REP + state)) {
      if (!bit(probs + REP0 + state)) {
        if (!bit(probs + LONG + state)) {
          state = state < 7 ? 9 : 11;
          *out = out[-(int)r0];
          out++;
          continue;
        }
      } else {
        u32 d;
        if (!bit(probs + REP1 + state)) d = r1;
        else {
          if (!bit(probs + REP2 + state)) d = r2;
          else { d = r3; r3 = r2; }
          r2 = r1;
        }
        r1 = r0;
        r0 = d;
      }
      len = length(probs + REPLEN);
      state = state < 7 ? 8 : 11;
    } else {
      u32 slot;
      r3 = r2; r2 = r1; r1 = r0;
      len = length(probs + LEN);
      state = state < 7 ? 7 : 10;
      slot = tree(probs + SLOT + ((len < 4 ? len : 3) << 6), 6);
      r0 = slot;
      if (slot >= 4) {
        u32 n = (slot >> 1) - 1;
        r0 = (2 | (slot & 1)) << n;
        if (slot < 14) r0 += backward(probs + SPEC + r0 - slot, n);
        else {
          u32 v = 0;
          for (n -= 4; n; n--) {
            if (range < 1u << 24) { range <<= 8; code = code << 8 | *in++; }
            range >>= 1;
            v <<= 1;
            if (code >= range) { code -= range; v |= 1; }
          }
          r0 += (v << 4) + backward(probs + ALIGN, 4);
        }
      }
      if (r0 == ~0u) break;
      r0++;
    }
    for (len += 2; len; len--, out++) *out = out[-(int)r0];
  }
  return (unsigned long long)(u32)start << 32;
}
