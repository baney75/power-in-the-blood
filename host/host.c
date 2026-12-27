/* Runs the Blood program on Windows, Mac, Linux, BSD and Android. build.sh turns power.wasm into C
 * with wasm2c and compiles it together with this file, so that the result is one plain program. */
#include "power.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define WOKEN 0xFFFFFFFFu

struct w2c_env { w2c_power *m; int argc; char **argv; };
static struct w2c_env env;
static w2c_power module;

/* Copies out of and into the program's memory, which wasm2c keeps back to front on big-endian chips. */
static void take(struct w2c_env *e, void *to, u32 p, u32 n) {
  wasm_rt_memory_t *m = w2c_power_memory(e->m);
#if WABT_BIG_ENDIAN
  for (u32 i = 0; i < n; i++) ((u8 *)to)[i] = m->data[m->size - 1 - p - i];
#else
  memcpy(to, m->data + p, n);
#endif
}
static u32 put(struct w2c_env *e, u32 p, u32 cap, const void *s, size_t n) {
  wasm_rt_memory_t *m = w2c_power_memory(e->m);
  if (n > cap) n = cap;
#if WABT_BIG_ENDIAN
  for (size_t i = 0; i < n; i++) m->data[m->size - 1 - p - i] = ((const u8 *)s)[i];
#else
  memcpy(m->data + p, s, n);
#endif
  return (u32)n;
}

#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#include <io.h>
static DWORD in_mode, out_mode;
static HANDLE in, out;
static int screen;
static int cols_rows(int *w, int *h) {
  CONSOLE_SCREEN_BUFFER_INFO i;
  if (!screen || !GetConsoleScreenBufferInfo(out, &i)) return 0;
  *w = i.srWindow.Right - i.srWindow.Left + 1;
  *h = i.srWindow.Bottom - i.srWindow.Top + 1;
  return 1;
}
static void start(void) {
  in = GetStdHandle(STD_INPUT_HANDLE);
  out = GetStdHandle(STD_OUTPUT_HANDLE);
  screen = GetConsoleMode(out, &out_mode) && GetConsoleMode(in, &in_mode);
  if (screen) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    SetConsoleTitleA("Power in the Blood");
    SetConsoleMode(out, out_mode | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
  } else {
    _setmode(1, 0x8000); /* binary */
  }
}
static void finish(void) { if (screen) SetConsoleMode(out, out_mode); }
void w2c_env_pw_raw(struct w2c_env *e, u32 on) {
  (void)e;
  SetConsoleMode(in, on ? ENABLE_VIRTUAL_TERMINAL_INPUT | ENABLE_WINDOW_INPUT | ENABLE_EXTENDED_FLAGS | ENABLE_MOUSE_INPUT : in_mode);
}
/* Keys come as records. With virtual terminal input on, arrows and the mouse arrive as the same
 * escape sequences a Unix terminal sends, one character to a record. */
u32 w2c_env_pw_read(struct w2c_env *e, u32 p, u32 cap) {
  INPUT_RECORD r[64];
  DWORD n = 0, i, k;
  WCHAR w[256];
  char text[768];
  int c = 0;
  if (!ReadConsoleInputW(in, r, 64, &n)) return 0;
  for (i = 0; i < n; i++) {
    KEY_EVENT_RECORD *q = &r[i].Event.KeyEvent;
    if (r[i].EventType != KEY_EVENT || !q->bKeyDown || !q->uChar.UnicodeChar) continue;
    for (k = 0; k < q->wRepeatCount && c < 256; k++) w[c++] = q->uChar.UnicodeChar;
  }
  if (!c) return WOKEN;
  c = WideCharToMultiByte(CP_UTF8, 0, w, c, text, sizeof text, NULL, NULL);
  return put(e, p, cap, text, (size_t)c);
}
#else
#include <poll.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
static struct termios before;
static int screen, raw;
static int cols_rows(int *w, int *h) {
  struct winsize s;
  if (!screen) return 0;
  if (ioctl(1, TIOCGWINSZ, &s) || !s.ws_col || !s.ws_row) { *w = 80; *h = 24; return 1; }
  *w = s.ws_col; *h = s.ws_row;
  return 1;
}
static void finish(void) { if (raw) tcsetattr(0, TCSAFLUSH, &before); raw = 0; }
static void killed(int s) {
  static const char bye[] = "\x1b[?1006l\x1b[?1000l\x1b[?7h\x1b[?25h\x1b[0m\x1b[?1049l";
  if (raw) { ssize_t n = write(1, bye, sizeof bye - 1); (void)n; }
  finish();
  signal(s, SIG_DFL);
  raise(s);
}
static void resized(int s) { (void)s; }
static void start(void) { screen = isatty(1); }
void w2c_env_pw_raw(struct w2c_env *e, u32 on) {
  struct termios t;
  struct sigaction a;
  (void)e;
  if (!on) { finish(); return; }
  if (tcgetattr(0, &before)) return;
  t = before;
  t.c_iflag &= ~(tcflag_t)(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
  t.c_oflag &= ~(tcflag_t)OPOST;
  t.c_lflag &= ~(tcflag_t)(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
  t.c_cflag = (t.c_cflag & ~(tcflag_t)(CSIZE | PARENB)) | CS8;
  t.c_cc[VMIN] = 1;
  t.c_cc[VTIME] = 0;
  raw = 1;
  signal(SIGTERM, killed);
  signal(SIGHUP, killed);
  memset(&a, 0, sizeof a);
  a.sa_handler = resized; /* only to interrupt the wait below */
  sigaction(SIGWINCH, &a, NULL);
  tcsetattr(0, TCSAFLUSH, &t);
}
u32 w2c_env_pw_read(struct w2c_env *e, u32 p, u32 cap) {
  struct pollfd f = { 0, POLLIN, 0 };
  char text[4096];
  ssize_t n;
  if (poll(&f, 1, 1000) <= 0) return WOKEN;
  n = read(0, text, cap < sizeof text ? cap : sizeof text);
  return n > 0 ? put(e, p, cap, text, (size_t)n) : 0;
}
#endif

void w2c_env_pw_write(struct w2c_env *e, u32 p, u32 n) {
  char text[4096];
  while (n) {
    u32 k = n < sizeof text ? n : (u32)sizeof text;
    take(e, text, p, k);
    fwrite(text, 1, k, stdout);
    p += k;
    n -= k;
  }
  fflush(stdout);
}
u32 w2c_env_pw_size(struct w2c_env *e) {
  int w = 0, h = 0;
  (void)e;
  if (!cols_rows(&w, &h)) return 0;
  return (u32)w << 16 | (u32)(h & 0xFFFF);
}
u32 w2c_env_pw_args(struct w2c_env *e, u32 p, u32 cap) {
  u32 n = 0;
  for (int i = 1; i < e->argc; i++) {
    size_t k = strlen(e->argv[i]) + 1;
    if (n + k > cap) break;
    n += put(e, p + n, cap - n, e->argv[i], k);
  }
  return n;
}
u32 w2c_env_pw_env(struct w2c_env *e, u32 np, u32 nn, u32 p, u32 cap) {
  char name[32];
  const char *v;
  if (nn >= sizeof name) return 0;
  take(e, name, np, nn);
  name[nn] = 0;
  v = getenv(name);
#ifdef _WIN32
  /* The Windows console shows every color and UTF-8, but doesn't say so. */
  if (!v && !strcmp(name, "COLORTERM")) v = "truecolor";
  if (!strcmp(name, "LC_ALL")) v = "UTF-8";
#elif defined(__APPLE__) || defined(__ANDROID__)
  if (!v && !strcmp(name, "LANG")) v = "UTF-8";
#endif
  return v ? put(e, p, cap, v, strlen(v)) : 0;
}

/* The reader's place: one line in the home folder. */
static FILE *place(const char *mode) {
  char path[1024];
  const char *d = getenv("XDG_STATE_HOME"), *dot = "";
  if (!d || !*d) { d = getenv("HOME"); dot = "."; }
#ifdef _WIN32
  if (!d || !*d) d = getenv("APPDATA");
#endif
  if (!d || !*d || snprintf(path, sizeof path, "%s/%spower-in-the-blood", d, dot) >= (int)sizeof path) return NULL;
  return fopen(path, mode);
}
u32 w2c_env_pw_load(struct w2c_env *e, u32 p, u32 cap) {
  FILE *f = place("rb");
  char text[256];
  size_t n = 0;
  if (f) { n = fread(text, 1, sizeof text, f); fclose(f); }
  return put(e, p, cap, text, n);
}
void w2c_env_pw_save(struct w2c_env *e, u32 p, u32 n) {
  FILE *f = place("wb");
  char text[256];
  if (n > sizeof text) n = sizeof text;
  take(e, text, p, n);
  if (f) { fwrite(text, 1, n, f); fclose(f); }
}
u32 w2c_env_pw_seed(struct w2c_env *e) { (void)e; return (u32)time(NULL) * 2654435761u >> 7; }

#include "serve.c"

#define PIB_HOST
#include "../native/update.c"
int main(int argc, char **argv) {
  if (argc == 2 && !strcmp(argv[1], "--build")) return pib_update(0);
  if (argc >= 2 && !strcmp(argv[1], "update"))
    return pib_update(argc == 2 ? 2 : argc == 3 && !strcmp(argv[2], "--check") ? 1 : 3);
  u32 code;
  env.m = &module;
  env.argc = argc;
  env.argv = argv;
  start();
  wasm_rt_init();
  wasm2c_power_instantiate(&module, &env);
  w2c_power_0x5F_wasm_call_ctors(&module);
  code = w2c_power_pw_main(&module);
  finish();
  return (int)code;
}

#if defined(__ARM_ARCH) && __ARM_ARCH < 6
/* Chips this old have no instruction for these, and the C library asks for them. There's only ever one
 * thread here, so plain reads and writes do. */
#define OLD(size, type) \
  type old_cas_##size(volatile type *p, type was, type to) __asm__("__sync_val_compare_and_swap_" #size); \
  type old_cas_##size(volatile type *p, type was, type to) { type v = *p; if (v == was) *p = to; return v; } \
  type old_set_##size(volatile type *p, type to) __asm__("__sync_lock_test_and_set_" #size); \
  type old_set_##size(volatile type *p, type to) { type v = *p; *p = to; return v; }
OLD(1, unsigned char)
OLD(2, unsigned short)
OLD(4, unsigned)
#endif
