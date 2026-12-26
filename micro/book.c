/* The whole Bible as one file, and as a USB drive. See book.h. */
#include "book.h"
#include "look.h"
#include "store.h"
#ifdef PW_MEASURING
static const unsigned short part_sizes[PW_FILES][PW_PARTS] = { { 0 } };
#define PW_WEB_SIZE 0ul
#define PW_TEXT_SIZE 0ul
#else
#include "sizes.h" /* part_sizes, PW_WEB_SIZE, PW_TEXT_SIZE */
#endif

typedef struct { pw_out out; void *me; } to;
static void say(const to *t, const char *s) {
  unsigned n = 0;
  while (s[n]) n++;
  t->out(t->me, s, n);
}
static void num(const to *t, int v) {
  char b[8];
  int i = 8;
  do b[--i] = (char)('0' + v % 10); while (v /= 10);
  t->out(t->me, b + i, (unsigned)(8 - i));
}

/* ---- The parts ---- */

static void web(const to *t, int part) {
  int k, c = part - 1, i;
  if (!part) {
    say(t, PAGE "#up{position:fixed;right:.6em;bottom:.6em;background:#b3151b;color:#fff;padding:.4em .8em;border-radius:.5em;text-decoration:none}"
      "h1{padding-top:2em}</style><a id=up href='#top'>Books</a><h1 id=top><span class=w>&#10013;</span><br>The Holy Bible</h1><p class=c>Berean Standard Bible</p><nav>");
    for (k = 0; k < 66; k++) {
      if (k == 39) say(t, "</nav><hr><nav>");
      say(t, "<a href='#b"); num(t, k); say(t, "'>"); say(t, pw_book_name(k)); say(t, "</a> ");
    }
    say(t, "</nav>\n");
    return;
  }
  if (part == PW_PARTS - 1) {
    say(t, "<hr><p class=c>This Bible is free. Copy it and give it away.<br>baney75.github.io/power-in-the-blood</p></html>\n");
    return;
  }
  k = pw_book_of(c);
  i = pw_first_chapter(k);
  if (c == i) {
    say(t, "<h1 id=b"); num(t, k); say(t, ">"); say(t, pw_book_name(k)); say(t, "</h1><nav>");
    for (; i < pw_first_chapter(k + 1); i++) {
      say(t, "<a href='#c"); num(t, i); say(t, "'>"); num(t, i - pw_first_chapter(k) + 1); say(t, "</a> ");
    }
    say(t, "</nav>\n");
  }
  say(t, "<h2 id=c"); num(t, c); say(t, ">"); say(t, k == 18 ? "Psalm" : pw_book_name(k)); say(t, " ");
  num(t, c - pw_first_chapter(k) + 1); say(t, "</h2>\n");
  pw_chapter(c, 0, 0, PW_HTML, 0, t->out, t->me);
}

static void plain(const to *t, int part) {
  int k, c = part - 1;
  if (!part) { say(t, "THE HOLY BIBLE\r\nBerean Standard Bible\r\n"); return; }
  if (part == PW_PARTS - 1) { say(t, "\r\n\r\nThis Bible is free. Copy it and give it away.\r\nbaney75.github.io/power-in-the-blood\r\n"); return; }
  k = pw_book_of(c);
  say(t, "\r\n\r\n"); say(t, k == 18 ? "Psalm" : pw_book_name(k)); say(t, " "); num(t, c - pw_first_chapter(k) + 1); say(t, "\r\n\r\n");
  pw_chapter(c, 0, 0, PW_PLAIN, 0, t->out, t->me);
}

void pw_part(int file, int part, pw_out out, void *me) {
  to t;
  t.out = out; t.me = me;
  if (file == PW_WEB_FILE) web(&t, part); else plain(&t, part);
}

/* ---- Any piece of a file ---- */

unsigned long pw_file_size(int file) { return file == PW_WEB_FILE ? PW_WEB_SIZE : PW_TEXT_SIZE; }

/* Lets through only the n bytes after the first `skip`. */
typedef struct { unsigned long skip; char *to; unsigned n; } window;
static void pass(void *me, const char *s, unsigned n) {
  window *w = (window *)me;
  if (w->skip >= n) { w->skip -= n; return; }
  s += w->skip; n -= (unsigned)w->skip; w->skip = 0;
  if (n > w->n) n = w->n;
  w->n -= n;
  while (n--) *w->to++ = *s++;
}

void pw_file_read(int file, pw_spot *p, unsigned long at, char *dst, unsigned n) {
  if (at < p->at) p->part = 0, p->at = 0;
  while (n && p->part < PW_PARTS) {
    unsigned long size = PW_READ16(&part_sizes[file][p->part]);
    if (at < p->at + size) {
      window w;
      unsigned long left = p->at + size - at;
      unsigned k = left < n ? (unsigned)left : n;
      w.skip = at - p->at; w.to = dst; w.n = k;
      pw_part(file, p->part, pass, &w);
      at += k; dst += k; n -= k;
      if (!n) return;
    }
    p->at += size;
    p->part++;
  }
  while (n--) *dst++ = 0;
}

/* ---- The drive ----
 * Block 0 says there's one partition, which starts at block 2048 as on any new USB stick. In it is a
 * FAT16 file system: a first block, two copies of the table of clusters, the folder, then the files. */

#ifndef PW_NO_DISK
/* The last thing read is kept, since a computer reads in small bites. */
#ifndef PW_KEEP
#define PW_KEEP 16384
#endif
#define START 2048ul
#define PER 4ul /* blocks to a cluster */
#define CLUSTERS(size) (((size) + PER * 512 - 1) / (PER * 512))
#define WEB CLUSTERS(PW_WEB_SIZE)
#define TEXT CLUSTERS(PW_TEXT_SIZE)
#define FREE 8ul
#define ALL (WEB + TEXT + FREE)
#define TABLE (((ALL + 2) * 2 + 511) / 512)
#define FOLDER (1 + 2 * TABLE)
#define FILES (FOLDER + 32)
#define SIZE (FILES + ALL * PER)
const unsigned long pw_disk_blocks = START + SIZE;
/* FAT16 is any drive with between these many clusters, whatever it says it is. */
typedef char clusters_must_suit_fat16[PW_WEB_SIZE == 0 || (ALL >= 4085 && ALL < 65525) ? 1 : -1];

static void le(char *b, int at, unsigned long v, int n) { while (n--) { b[at++] = (char)(v & 255); v >>= 8; } }
static void put(char *b, int at, const char *s, int n) { while (n--) b[at++] = *s++; }

/* A folder entry, and before it the two that hold the long name, last part first. */
static void entry(char *b, const char *name, const char *dos, unsigned long cluster, unsigned long size) {
  static const unsigned char places[13] = { 1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30 };
  int part, i, sum = 0, end = 0;
  while (name[end]) end++;
  for (i = 0; i < 11; i++) sum = (((sum & 1) << 7 | sum >> 1) + (unsigned char)dos[i]) & 255;
  for (part = 2; part; part--, b += 32) {
    b[0] = (char)(part == 2 ? 0x42 : 1);
    b[11] = 15;
    b[13] = (char)sum;
    for (i = 0; i < 13; i++) {
      int k = (part - 1) * 13 + i;
      le(b, places[i], k < end ? (unsigned char)name[k] : k == end ? 0 : 0xFFFF, 2);
    }
  }
  put(b, 0, dos, 11);
  b[11] = 1; /* read only */
  le(b, 16, 0x5C21, 2); le(b, 18, 0x5C21, 2); le(b, 24, 0x5C21, 2); /* 1 January 2026 */
  le(b, 26, cluster, 2);
  le(b, 28, size, 4);
}

/* What a block outside the files holds. */
static void system_block(unsigned long at, char *b) {
  int i;
  for (i = 0; i < 512; i++) b[i] = 0;
  if (!at) {
    b[446 + 4] = 0x0E;
    b[446 + 1] = (char)0xFE; b[446 + 2] = b[446 + 3] = (char)0xFF;
    b[446 + 5] = (char)0xFE; b[446 + 6] = b[446 + 7] = (char)0xFF;
    le(b, 440, 0x33B1B1E5ul, 4);
    le(b, 446 + 8, START, 4);
    le(b, 446 + 12, SIZE, 4);
    le(b, 510, 0xAA55, 2);
    return;
  }
  if (at < START) return;
  at -= START;
  if (!at) {
    put(b, 0, "\353\074\220MSDOS5.0", 11);
    le(b, 11, 512, 2); b[13] = (char)PER; le(b, 14, 1, 2); b[16] = 2; le(b, 17, 512, 2);
    le(b, 19, SIZE < 65536ul ? SIZE : 0, 2); b[21] = (char)0xF8; le(b, 22, TABLE, 2); le(b, 24, 63, 2); le(b, 26, 255, 2);
    le(b, 28, START, 4); le(b, 32, SIZE < 65536ul ? 0 : SIZE, 4);
    b[36] = (char)0x80; b[38] = 0x29; le(b, 39, 0x31603316ul, 4);
    put(b, 43, "BIBLE      FAT16   ", 19);
    b[62] = (char)0xEB; b[63] = (char)0xFE; /* a PC that starts from it just waits */
    le(b, 510, 0xAA55, 2);
  } else if (at < FOLDER) {
    /* Each cluster names the next one, and a file's last names none. */
    unsigned long c = (at - 1) % TABLE * 256;
    for (i = 0; i < 256; i++, c++) {
      unsigned long to = c + 1;
      if (c < 2) to = c ? 0xFFFF : 0xFFF8;
      else if (c == WEB + 1 || c == WEB + TEXT + 1) to = 0xFFFF;
      else if (c > WEB + TEXT + 1) to = 0;
      le(b, i * 2, to, 2);
    }
  } else if (at == FOLDER) {
    put(b, 0, "BIBLE      \010", 12);
    le(b, 22, 0, 2); le(b, 24, 0x5C21, 2);
    entry(b + 32, "The Holy Bible.html", "THEHOL~1HTM", 2, PW_WEB_SIZE);
    entry(b + 128, "The Holy Bible.txt", "THEHOL~1TXT", 2 + WEB, PW_TEXT_SIZE);
  }
}

void pw_disk_read(unsigned long block, unsigned offset, char *dst, unsigned n) {
  static char kept[PW_KEEP];
  static unsigned long from;
  static int file = -1;
  static pw_spot spots[PW_FILES];
  block += offset / 512;
  offset %= 512;
  while (n) {
    unsigned k = 512 - offset < n ? 512 - offset : n, i;
    unsigned long at = 0;
    int f = -1;
    if (block >= START + FILES) {
      at = (block - START - FILES) * 512;
      if (at < WEB * PER * 512) f = PW_WEB_FILE;
      else if ((at -= WEB * PER * 512) < TEXT * PER * 512) f = PW_TEXT_FILE;
    }
    if (f >= 0) {
      if (f != file || at < from || at + 512 > from + sizeof kept) {
        file = f;
        from = at;
        pw_file_read(f, &spots[f], at, kept, sizeof kept);
      }
      for (i = 0; i < k; i++) dst[i] = kept[at - from + offset + i];
    } else {
      char b[512];
      if (block < START + FILES) system_block(block, b);
      else for (i = 0; i < 512; i++) b[i] = 0;
      for (i = 0; i < k; i++) dst[i] = b[offset + i];
    }
    dst += k; n -= k; block++; offset = 0;
  }
}
#endif
