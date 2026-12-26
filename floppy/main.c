/* The Bible on a bare PC: no operating system, only this. It gives the Blood program (as C, from
 * wasm2c) a screen, a keyboard and memory. The screen is VGA text with colors of our own. */
#include "power.h"

struct w2c_env { int none; };
static struct w2c_env env;
static w2c_power module;
extern u8 heap_start[];
extern void restart(void);

/* ---- C's own functions ---- */
void *memcpy(void *d, const void *s, size_t n) {
  void *r = d;
  size_t words = n >> 2;
  n &= 3;
  __asm__ volatile("rep movsl; movl %3, %%ecx; rep movsb" : "+D"(d), "+S"(s), "+c"(words) : "r"(n) : "memory");
  return r;
}
void *memset(void *d, int c, size_t n) {
  void *r = d;
  size_t words = n >> 2;
  n &= 3;
  __asm__ volatile("rep stosl; movl %3, %%ecx; rep stosb" : "+D"(d), "+c"(words) : "a"((u32)(u8)c * 0x01010101u), "r"(n) : "memory");
  return r;
}
void *memmove(void *d, const void *s, size_t n) {
  u8 *a = d;
  const u8 *b = s;
  if (a <= b || a >= b + n) return memcpy(d, s, n);
  __asm__ volatile("std; rep movsb; cld" : "+c"(n) : "D"(a + n - 1), "S"(b + n - 1) : "memory");
  return d;
}
int memcmp(const void *a, const void *b, size_t n) {
  const u8 *x = a, *y = b;
  for (; n; n--, x++, y++) if (*x != *y) return *x - *y;
  return 0;
}
/* 64-bit division, which a 386 does in halves. */
static u64 divide(u64 a, u64 b, u64 *rest) {
  u64 q = 0, r = 0;
  u32 hi = (u32)(a >> 32), lo = (u32)a, d = (u32)b;
  if (!(b >> 32) && d) {
    u32 qh = hi / d, ql, rr = hi % d;
    __asm__("divl %4" : "=a"(ql), "=d"(rr) : "a"(lo), "d"(rr), "r"(d));
    *rest = rr;
    return (u64)qh << 32 | ql;
  }
  for (int i = 63; i >= 0; i--) {
    r = r << 1 | (a >> i & 1);
    if (r >= b) { r -= b; q |= (u64)1 << i; }
  }
  *rest = r;
  return q;
}
u64 __udivdi3(u64 a, u64 b) { u64 r; return divide(a, b, &r); }
u64 __umoddi3(u64 a, u64 b) { u64 r; divide(a, b, &r); return r; }
s64 __divdi3(s64 a, s64 b) { u64 r, q = divide(a < 0 ? -(u64)a : (u64)a, b < 0 ? -(u64)b : (u64)b, &r); return (a < 0) != (b < 0) ? -(s64)q : (s64)q; }
s64 __moddi3(s64 a, s64 b) { u64 r; divide(a < 0 ? -(u64)a : (u64)a, b < 0 ? -(u64)b : (u64)b, &r); return a < 0 ? -(s64)r : (s64)r; }

/* ---- What wasm2c's code asks of us ---- */
static u32 pages_most;
void wasm_rt_trap(wasm_rt_trap_t why) { (void)why; restart(); for (;;) ; }
bool wasm_rt_is_initialized(void) { return true; }
void wasm_rt_allocate_memory(wasm_rt_memory_t *m, u64 first, u64 most, bool is64) {
  (void)is64;
  m->data = heap_start;
  m->pages = first;
  m->max_pages = most < pages_most ? most : pages_most;
  m->size = first << 16;
  memset(m->data, 0, (size_t)m->size);
}
u64 wasm_rt_grow_memory(wasm_rt_memory_t *m, u64 more) {
  u64 was = m->pages;
  if (more > m->max_pages - was) return (u32)-1;
  memset(m->data + m->size, 0, (size_t)more << 16);
  m->pages += more;
  m->size += more << 16;
  return was;
}
void wasm_rt_free_memory(wasm_rt_memory_t *m) { (void)m; }
static wasm_rt_funcref_t slots[64];
void wasm_rt_allocate_funcref_table(wasm_rt_funcref_table_t *t, u32 n, u32 most) {
  if (n > 64) wasm_rt_trap(WASM_RT_TRAP_OOB);
  memset(slots, 0, sizeof slots);
  t->data = slots;
  t->size = n;
  t->max_size = most;
}
void wasm_rt_free_funcref_table(wasm_rt_funcref_table_t *t) { (void)t; }

static u8 inb(u16 p) { u8 v; __asm__ volatile("inb %1, %0" : "=a"(v) : "Nd"(p)); return v; }
static void outb(u16 p, u8 v) { __asm__ volatile("outb %0, %1" : : "a"(v), "Nd"(p)); }

/* ---- Screen ---- */
enum { COLS = 80, ROWS = 25 };
#define SCREEN ((volatile u16 *)0xB8000)
/* page, text, bold, red, gold, gray, five shades of the cross, five of its glow */
static const u8 COLORS[16][3] = {
  { 11, 11, 12 }, { 208, 204, 196 }, { 255, 253, 247 }, { 255, 112, 100 }, { 214, 174, 102 }, { 142, 137, 129 },
  { 112, 8, 19 }, { 156, 17, 27 }, { 198, 30, 37 }, { 224, 66, 62 }, { 255, 112, 92 },
  { 22, 13, 14 }, { 36, 15, 16 }, { 52, 17, 18 }, { 68, 20, 22 }, { 88, 22, 24 },
};
static void colors(void) {
  int i;
  (void)inb(0x3DA);
  for (i = 0; i < 16; i++) { outb(0x3C0, (u8)i); outb(0x3C0, (u8)i); }
  outb(0x3C0, 0x20);
  outb(0x3C8, 0);
  for (i = 0; i < 48; i++) outb(0x3C9, COLORS[i / 3][i % 3] >> 2);
}
static u8 nearest(const u32 *c) {
  static u32 last[3] = { 999 };
  static u8 was;
  u32 best = ~0u;
  int i, k;
  if (last[0] == c[0] && last[1] == c[1] && last[2] == c[2]) return was;
  for (i = 0; i < 16; i++) {
    u32 d = 0;
    for (k = 0; k < 3; k++) { int e = (int)c[k] - COLORS[i][k]; d += (u32)(e * e); }
    if (d < best) { best = d; was = (u8)i; }
  }
  for (k = 0; k < 3; k++) last[k] = c[k];
  return was;
}

/* The character set's place for each character the program prints beyond ASCII. The first 32 are the
 * glyphs in glyphs.inc, in order. */
static u8 glyph(u32 c) {
  static const u16 more[] = { 0x2018, 0x2019, 0x201C, 0x201D, 0x2013, 0x2014, 0x2026, 0x203A, 0x113, 0x14D };
  static const u8 hebrew[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 10, 11, 12, 12, 13, 13, 14, 15, 16, 16, 17, 17, 18, 19, 20, 21 };
  u32 i;
  if (c < 0x80) return (u8)c;
  for (i = 0; i < 10; i++) if (more[i] == c) return (u8)(0x80 + i);
  if (c >= 0x5D0 && c <= 0x5EA) return (u8)(0x8A + hebrew[c - 0x5D0]);
  switch (c) {
    case 0x2580: return 0xDF; case 0x2584: return 0xDC; case 0x2588: return 0xDB;
    case 0x2500: return 0xC4; case 0x2501: return 0xCD;
    case 0x2190: return 0x1B; case 0x2191: return 0x18; case 0x2192: return 0x1A; case 0x2193: return 0x19;
    case 0xA0: return ' ';
  }
  return '?';
}

static int col, row;
static u8 ink = 1, ground;
static void styled(const u32 *n, int k) {
  int i;
  bool swap = false;
  for (i = 0; i < k; i++) {
    if (n[i] == 0) { ink = 1; ground = 0; }
    else if (n[i] == 1) ink = 2;
    else if (n[i] == 4) ground = 14; /* a match in a search */
    else if (n[i] == 7) swap = true;
    else if (n[i] == 30) ink = 0;
    else if (n[i] == 107) ground = 2;
    else if ((n[i] == 38 || n[i] == 48) && i + 4 < k && n[i + 1] == 2) {
      u8 c = nearest(n + i + 2);
      if (n[i] == 38) ink = c; else ground = c;
      i += 4;
    }
  }
  if (swap) { ground = ink; ink = 0; }
}
static void clear(int from, int to) { for (; from < to; from++) SCREEN[from] = 0x0100 | ' '; }
static void show(const u8 *s, const u8 *end) {
  while (s < end) {
    u32 c = *s++;
    if (c == 27 && s < end && *s == '[') {
      u32 n[16] = { 0 };
      int k = 0;
      bool ours = false;
      for (s++; s < end && (*s < '@' || *s > '~'); s++) {
        if (*s == ';') { if (k < 15) k++; }
        else if (*s >= '0' && *s <= '9') n[k] = n[k] * 10 + *s - '0';
        else ours = true;
      }
      if (s == end) return;
      c = *s++;
      if (ours) continue;
      if (c == 'm') styled(n, k + 1);
      else if (c == 'H') { row = n[0] ? (int)n[0] - 1 : 0; col = n[1] ? (int)n[1] - 1 : 0; }
      else if (c == 'K') { if (row < ROWS && col < COLS) clear(row * COLS + col, (row + 1) * COLS); }
      else if (c == 'J') clear(0, ROWS * COLS);
      continue;
    }
    if (c == 27) { while (s < end && *s != 7) s++; s++; continue; } /* a question for a terminal */
    if (c >= 0xC0) {
      int more = c >= 0xE0 ? 2 : 1;
      c &= c >= 0xE0 ? 15 : 31;
      while (more-- && s < end) c = c << 6 | (*s++ & 63);
    }
    if (c < ' ') continue;
    if (row < ROWS && col < COLS) SCREEN[row * COLS + col] = (u16)((ground << 4 | ink) << 8 | glyph(c));
    col++;
  }
}

/* ---- Keyboard ---- */
static volatile u8 codes[64], code_in, code_out;
void key_came(void) {
  u8 c = inb(0x60), next = (u8)((code_in + 1) & 63);
  if (next != code_out) { codes[code_in] = c; code_in = next; }
  outb(0x20, 0x20);
}
struct gate { u16 low, code; u8 zero, kind; u16 high; } __attribute__((packed));
static struct gate gates[256];
extern void on_key(void), on_fault(void), on_other(void);
static void set_gate(int i, void (*f)(void)) {
  u32 a = (u32)f;
  struct gate g = { (u16)a, 8, 0, 0x8E, (u16)(a >> 16) };
  gates[i] = g;
}
static void keyboard(void) {
  struct { u16 size; u32 at; } __attribute__((packed)) p = { sizeof gates - 1, (u32)gates };
  int i;
  for (i = 0; i < 256; i++) set_gate(i, i < 32 ? on_fault : on_other);
  /* Move the interrupt chip clear of the processor's own numbers, and let only the keyboard through. */
  outb(0x20, 0x11); outb(0xA0, 0x11);
  outb(0x21, 0x20); outb(0xA1, 0x28);
  outb(0x21, 4); outb(0xA1, 2);
  outb(0x21, 1); outb(0xA1, 1);
  outb(0x21, 0xFD); outb(0xA1, 0xFF);
  set_gate(0x21, on_key);
  __asm__ volatile("lidt %0" : : "m"(p));
  while (inb(0x64) & 1) (void)inb(0x60);
}
/* What a key types, as a terminal would send it. */
static const char *typed(u8 c, char *one) {
  static const char plain[] = "\0\0331234567890-=\177\tqwertyuiop[]\r\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ";
  static const char shifted[] = "\0\033!@#$%^&*()_+\177\tQWERTYUIOP{}\r\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ";
  static bool shift, caps, ctrl;
  char k;
  if (c == 0xE0 || c == 0xE1) return "";
  if ((c & 0x7F) == 0x2A || (c & 0x7F) == 0x36) { shift = !(c & 0x80); return ""; }
  if ((c & 0x7F) == 0x1D) { ctrl = !(c & 0x80); return ""; }
  if (c & 0x80) return "";
  switch (c) {
    case 0x3A: caps = !caps; return "";
    case 0x48: return "\033[A"; case 0x50: return "\033[B"; case 0x4D: return "\033[C"; case 0x4B: return "\033[D";
    case 0x47: return "\033[H"; case 0x4F: return "\033[F"; case 0x49: return "\033[5~"; case 0x51: return "\033[6~";
    case 0x4A: return "-"; case 0x4E: return "+";
  }
  if (c >= sizeof plain - 1) return "";
  k = shift ? shifted[c] : plain[c];
  if (caps && ((k >= 'a' && k <= 'z') || (k >= 'A' && k <= 'Z'))) k ^= 32;
  if (ctrl) return "";
  one[0] = k;
  return one;
}

/* ---- The program's device ---- */
static u8 *at(u32 p) { return w2c_power_memory(&module)->data + p; }
static u32 put(u32 p, u32 cap, const char *s) {
  u32 n = 0;
  while (s[n] && n < cap) n++;
  memcpy(at(p), s, n);
  return n;
}
static bool told;
u32 w2c_env_pw_read(struct w2c_env *e, u32 p, u32 cap) {
  (void)e;
  /* Say what color is behind the text, as a terminal does when asked. */
  if (!told) { told = true; return put(p, cap, "\033]11;rgb:0b/0b/0c\007"); }
  {
    u32 n = 0;
    /* Wait for a key, then take whatever else has been typed: a slow machine draws once for all. */
    while (n + 8 < cap) {
      char one[2] = { 0, 0 };
      u8 c;
      __asm__ volatile("cli");
      if (code_in == code_out) {
        if (n) break;
        __asm__ volatile("sti; hlt");
        continue;
      }
      c = codes[code_out];
      code_out = (u8)((code_out + 1) & 63);
      __asm__ volatile("sti");
      n += put(p + n, cap - n, typed(c, one));
      if (n && c == 1) break; /* a lone Escape must come last, or it reads as the start of an arrow */
    }
    __asm__ volatile("sti");
    return n;
  }
}
void w2c_env_pw_write(struct w2c_env *e, u32 p, u32 n) { (void)e; show(at(p), at(p) + n); }
u32 w2c_env_pw_size(struct w2c_env *e) { (void)e; return COLS << 16 | ROWS; }
void w2c_env_pw_raw(struct w2c_env *e, u32 on) { (void)e; (void)on; }
u32 w2c_env_pw_args(struct w2c_env *e, u32 p, u32 cap) { (void)e; (void)p; (void)cap; return 0; }
u32 w2c_env_pw_env(struct w2c_env *e, u32 np, u32 nn, u32 p, u32 cap) {
  (void)e;
  if (nn == 4 && !memcmp(at(np), "TERM", 4)) return put(p, cap, "pc-256color");
  if (nn == 9 && !memcmp(at(np), "COLORTERM", 9)) return put(p, cap, "truecolor");
  if (nn == 4 && !memcmp(at(np), "LANG", 4)) return put(p, cap, "UTF-8");
  return 0;
}
/* The place lasts until the power goes off. */
static char place[64];
static u32 place_size;
u32 w2c_env_pw_load(struct w2c_env *e, u32 p, u32 cap) {
  (void)e;
  if (place_size > cap) return 0;
  memcpy(at(p), place, place_size);
  return place_size;
}
void w2c_env_pw_save(struct w2c_env *e, u32 p, u32 n) {
  (void)e;
  if (n <= sizeof place) { memcpy(place, at(p), n); place_size = n; }
}
/* No network on a floppy. */
u32 w2c_env_pw_listen(struct w2c_env *e, u32 port, u32 p, u32 cap) { (void)e; (void)port; (void)p; (void)cap; return 0; }
u32 w2c_env_pw_asked(struct w2c_env *e, u32 p, u32 cap) { (void)e; (void)p; (void)cap; return 0; }
void w2c_env_pw_answer(struct w2c_env *e, u32 p, u32 n, u32 file) { (void)e; (void)p; (void)n; (void)file; }
u32 w2c_env_pw_seed(struct w2c_env *e) {
  u32 v = 0;
  int i;
  static const u8 clock[] = { 0, 2, 4, 7, 8 };
  (void)e;
  for (i = 0; i < 5; i++) { outb(0x70, clock[i]); v = v * 251 + inb(0x71); }
  return v * 2654435761u >> 7;
}

/* `memory` is how much there is past the first megabyte, in KB. */
void begin(u32 memory) {
  u32 end = memory > 0x2FFC00 ? 0xC0000000u : 0x100000 + memory * 1024;
  pages_most = end > (u32)heap_start ? (end - (u32)heap_start) >> 16 : 0;
  colors();
  clear(0, ROWS * COLS);
  keyboard();
  if (pages_most < 82) {
    static const u8 sorry[] = "\033[12;14H\033[0mThis computer needs 8 MB of memory to open the Bible.";
    show(sorry, sorry + sizeof sorry - 1);
    for (;;) __asm__ volatile("cli; hlt");
  }
  /* There's nowhere to quit to, so quitting starts over. */
  for (;;) {
    told = false;
    wasm2c_power_instantiate(&module, &env);
    w2c_power_0x5F_wasm_call_ctors(&module);
    w2c_power_pw_main(&module);
  }
}
