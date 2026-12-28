/* The Bible on a bare ARM chip: no operating system, no C library, 8 KB of memory. This is the kind of
 * chip inside kitchen appliances. It runs on a pretend one, so anybody can try it:
 *
 *   arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -Os -ffreestanding -nostdlib -I.. main.c ../power.c \
 *       ../toaster.c -T chip.ld -lgcc -o bible.elf
 *   qemu-system-arm -M mps2-an385 -nographic -kernel bible.elf
 *
 * Space turns the page, b goes back, n skips a book. For a real chip, change the addresses in chip.ld, and
 * the functions below to drive its screen and buttons. Build with -DSERIAL to type commands such as
 * "john 3:16" instead; that one searches, so give it 16K of memory in chip.ld. */
#include "power.h"
#include <stddef.h>

#ifndef COLS
#define COLS 20
#endif
#ifndef ROWS
#define ROWS 4
#endif

/* The serial port of the pretend chip. */
#define DATA (*(volatile unsigned *)0x40004000)
#define STATE (*(volatile unsigned *)0x40004004)
#define CONTROL (*(volatile unsigned *)0x40004008)
#define SPEED (*(volatile unsigned *)0x40004010)
static void put(char c) { while (STATE & 1) {} DATA = (unsigned char)c; }
static void say(const char *s) { while (*s) put(*s++); }
static int key(void) { while (!(STATE & 2)) {} return (int)(DATA & 255); }

void *memcpy(void *d, const void *s, size_t n) { char *a = d; const char *b = s; while (n--) *a++ = *b++; return d; }
void *memmove(void *d, const void *s, size_t n) {
  char *a = d; const char *b = s;
  if (a < b) while (n--) *a++ = *b++;
  else while (n--) a[n] = b[n];
  return d;
}
void *memset(void *d, int c, size_t n) { char *a = d; while (n--) *a++ = (char)c; return d; }
int memcmp(const void *x, const void *y, size_t n) {
  const unsigned char *a = x, *b = y;
  for (; n--; a++, b++) if (*a != *b) return *a - *b;
  return 0;
}
size_t strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }

#ifdef SERIAL
static void out(void *me, const char *s, unsigned n) { (void)me; while (n--) { if (*s == '\n') put('\r'); put(*s++); } }
static void run(void) {
  static char line[80];
  for (;;) {
    unsigned n = 0;
    int c;
    say("> ");
    while ((c = key()) != '\r' && c != '\n') if (n + 1 < sizeof line) line[n++] = (char)c;
    line[n] = 0;
    pw_command(line, PW_COLOR, 72, out, 0);
  }
}
#else
extern void toaster(void);
static char screen[ROWS][COLS];
void screen_clear(void) { memset(screen, ' ', sizeof screen); }
void screen_put(int row, int col, char c) { screen[row][col] = c; }
static void border(void) {
  int i;
  put('+');
  for (i = 0; i < COLS; i++) put('-');
  say("+\r\n");
}
void screen_done(void) {
  int r, c;
  say("\r\n"); border();
  for (r = 0; r < ROWS; r++) {
    put('|');
    for (c = 0; c < COLS; c++) put(screen[r][c]);
    say("|\r\n");
  }
  border();
}
int button(void) { int c = key(); return c == 'b' ? -1 : c == 'n'; }
static void run(void) { toaster(); }
#endif

extern unsigned data_from[], data_start[], data_end[], bss_start[], bss_end[], stack_top[];
void start(void) {
  unsigned *a, *b;
  for (a = data_start, b = data_from; a < data_end; ) *a++ = *b++;
  for (a = bss_start; a < bss_end; ) *a++ = 0;
  SPEED = 16;
  CONTROL = 3;
  run();
}
__attribute__((section(".vectors"), used)) static const void *const vectors[2] = { stack_top, (const void *)start };
