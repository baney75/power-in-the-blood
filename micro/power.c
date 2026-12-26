/* Reads the packed Bible straight from flash. The Blood version in ../power/codec.blood explains the
 * format; this is its decoder alone. */
#include "power.h"
#include "store.h"
#include "tables.h"

/* Must match power/codec.blood. */
enum { GLUE, NOTE_ON, NOTE_OFF, RED_ON, RED_OFF, VERSE, SKIP, END, P, Q1, Q2, BLANK, LI1, LI2, QR, D, S1, S2, R, LF, MS, QA, PC, FIRST_WORD };
#define CLASS_HINTS 32768u

/* ---- Decoding ---- */

typedef struct { pw_u32 x, at, k, p, end; } cursor;

static pw_u32 u16at(pw_u32 i) {
#ifdef PW_DATA_ELSEWHERE
  return pw_data_u16(i);
#else
  return PW_READ8(pw_data + i) | (pw_u32)PW_READ8(pw_data + i + 1) << 8;
#endif
}

static void open_at(cursor *c, int chapter) {
  c->at = PW_READ32(pw_chapters + chapter);
  c->x = u16at(c->at) | u16at(c->at + 2) << 16;
  c->at += 4;
  c->k = PW_FIRST_CLASS;
  c->p = c->end = 0;
}

static pw_u32 take(cursor *c, pw_u32 i, pw_u32 slot, int bits) {
  pw_u32 row = PW_READ32(pw_rows + i), after, start;
  while ((after = PW_READ32(pw_rows + i + 1)) >> 16 <= slot) { row = after; i++; }
  start = row >> 16;
  c->x = ((after >> 16) - start) * (c->x >> bits) + slot - start;
  if (c->x < 65536) { c->x = c->x << 16 | u16at(c->at); c->at += 2; }
  return row & 65535;
}

static pw_u32 next(cursor *c) {
  pw_u32 s, w;
  if (c->p < c->end) return PW_READ16(pw_phrases + c->p++);
  s = c->x & 16383;
  c->k = take(c, PW_READ16(pw_hints + CLASS_HINTS + c->k * 128 + (s >> 7)), s, 14);
  s = c->x & 32767;
  w = take(c, PW_READ16(pw_hints + c->k * 128 + (s >> 8)), s, 15);
  if (w < PW_WORDS) return w;
  w -= PW_WORDS;
  c->p = PW_READ16(pw_phrases + w);
  c->end = PW_READ16(pw_phrases + w + 1);
  return PW_READ16(pw_phrases + c->p++);
}

/* A word's letters, which must be read with PW_READ8. */
static const unsigned char *word(pw_u32 id, unsigned *n) {
  unsigned from = PW_READ16(pw_words + id);
  *n = (PW_READ16(pw_words + id + 1) - from) & 65535u;
  return pw_text + from + (id < PW_LONG ? 0 : 65536ul);
}

static int letter(const unsigned char *w) {
  int c = PW_READ8(w);
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c >= 0xC4 && c <= 0xD7);
}

/* ---- Books ---- */

static const char *const names[66] = {
  "Genesis", "Exodus", "Leviticus", "Numbers", "Deuteronomy", "Joshua", "Judges", "Ruth", "1 Samuel", "2 Samuel",
  "1 Kings", "2 Kings", "1 Chronicles", "2 Chronicles", "Ezra", "Nehemiah", "Esther", "Job", "Psalms", "Proverbs",
  "Ecclesiastes", "Song of Solomon", "Isaiah", "Jeremiah", "Lamentations", "Ezekiel", "Daniel", "Hosea", "Joel",
  "Amos", "Obadiah", "Jonah", "Micah", "Nahum", "Habakkuk", "Zephaniah", "Haggai", "Zechariah", "Malachi",
  "Matthew", "Mark", "Luke", "John", "Acts", "Romans", "1 Corinthians", "2 Corinthians", "Galatians", "Ephesians",
  "Philippians", "Colossians", "1 Thessalonians", "2 Thessalonians", "1 Timothy", "2 Timothy", "Titus", "Philemon",
  "Hebrews", "James", "1 Peter", "2 Peter", "1 John", "2 John", "3 John", "Jude", "Revelation"
};
/* Short forms that aren't the start of the right name. */
static const struct { const char *s; unsigned char book; } shorts[] = {
  { "gn", 0 }, { "lv", 2 }, { "nm", 3 }, { "dt", 4 }, { "jdg", 6 }, { "1sm", 8 }, { "2sm", 9 }, { "jb", 17 }, { "psalm", 18 },
  { "ps", 18 }, { "pr", 19 }, { "ec", 20 }, { "jer", 23 }, { "ezk", 25 }, { "dn", 26 }, { "jon", 31 }, { "mt", 39 },
  { "mk", 40 }, { "mrk", 40 }, { "lk", 41 }, { "jn", 42 }, { "jhn", 42 }, { "jo", 42 }, { "j", 42 }, { "ro", 44 }, { "rm", 44 },
  { "ga", 47 }, { "php", 49 }, { "phm", 56 }, { "phlm", 56 }, { "ja", 58 }, { "jas", 58 }, { "1pt", 59 }, { "2pt", 60 },
  { "1jn", 61 }, { "2jn", 62 }, { "3jn", 63 }, { "rv", 65 }
};

int pw_first_chapter(int book) { return PW_READ16(pw_books + book); }
int pw_book_of(int chapter) {
  int k = 0;
  while (k < 65 && pw_first_chapter(k + 1) <= chapter) k++;
  return k;
}
const char *pw_book_name(int book) { return names[book]; }

static int low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

/* Whether `name` starts with the n characters at s (or is exactly them), ignoring case and spaces. */
static int begins(const char *name, const char *s, unsigned n, int whole) {
  unsigned i;
  for (i = 0; i < n; i++) {
    if (s[i] == ' ' || s[i] == '.') continue;
    while (*name == ' ') name++;
    if (low(*name) != low(s[i])) return 0;
    name++;
  }
  return !whole || !*name;
}

int pw_find_book(const char *s, unsigned n) {
  unsigned i, any = 0;
  for (i = 0; i < n; i++) if (low(s[i]) >= 'a' && low(s[i]) <= 'z') any = 1;
  if (!any) return -1;
  for (i = 0; i < sizeof shorts / sizeof *shorts; i++) if (begins(shorts[i].s, s, n, 1)) return shorts[i].book;
  for (i = 0; i < 66; i++) if (begins(names[i], s, n, 0)) return (int)i;
  return -1;
}

/* ---- Printing ---- */

/* Wraps words as they come: `line` holds only the word being built. */
typedef struct {
  pw_out out;
  void *me;
  int style, width, col, cells, space, indent, red, lit;
  unsigned n;
  char word[64];
} printer;

static void raw(printer *p, const char *s) {
  unsigned n = 0;
  while (s[n]) n++;
  if (n) p->out(p->me, s, n);
}
static void color(printer *p, int red) {
  if (red == p->lit) return;
  p->lit = red;
  if (p->style == PW_HTML) raw(p, red ? "<b class=\"w\">" : "</b>");
  else if (p->style == PW_COLOR) raw(p, red ? "\033[31m" : "\033[0m");
  else if (p->style == PW_BOLD) raw(p, red ? "\033[1m" : "\033[0m");
}
static void newline(printer *p) {
  raw(p, p->style == PW_HTML ? "<br>" : "\r\n");
  p->col = 0;
}
static void flush(printer *p) {
  int i;
  if (!p->n) return;
  if (p->width && p->col && p->col + p->space + p->cells > p->width) {
    newline(p);
    for (i = 0; i < p->indent + 2 && p->indent; i++) { p->out(p->me, " ", 1); p->col++; }
  } else if (p->space) {
    p->out(p->me, " ", 1);
    p->col++;
  }
  color(p, p->red);
  p->out(p->me, p->word, p->n);
  p->col += p->cells;
  p->n = 0;
  p->cells = p->space = 0;
}
static void put(printer *p, int c) {
  if (c == ' ') {
    flush(p);
    if (p->col) p->space = 1;
    return;
  }
  if (p->n > sizeof p->word - 8) flush(p);
  if (p->style == PW_HTML && (c == '<' || c == '&')) {
    const char *e = c == '<' ? "&lt;" : "&amp;";
    while (*e) p->word[p->n++] = *e++;
  } else p->word[p->n++] = (char)c;
  if ((c & 0xC0) != 0x80) p->cells++;
}
/* Text, spelled in ASCII for plain displays. */
static void text(printer *p, const unsigned char *s, unsigned n) {
  unsigned i = 0;
  while (i < n) {
    int c = PW_READ8(s + i);
    if (c < 0x80 || p->style != PW_PLAIN) { put(p, c); i++; continue; }
    if (c == 0xE2) {
      c = PW_READ8(s + i + 2);
      put(p, c == 0x98 || c == 0x99 ? '\'' : c == 0x9C || c == 0x9D ? '"' : '-');
      i += 3;
    } else {
      put(p, c == 0xC4 ? 'e' : c == 0xC5 ? 'o' : '*');
      i += 2;
    }
  }
}
static void str(printer *p, const char *s) { while (*s) put(p, (unsigned char)*s++); }
static void number(printer *p, int n) {
  char b[8];
  int i = 0;
  do b[i++] = (char)('0' + n % 10); while (n /= 10);
  while (i) put(p, b[--i]);
}

static void start(printer *p, int style, int width, pw_out out, void *me) {
  p->out = out; p->me = me; p->style = style; p->width = style == PW_HTML ? 0 : width;
  p->col = p->cells = p->space = p->indent = p->red = p->lit = 0;
  p->n = 0;
}
/* Ends a paragraph, unless nothing was printed in it. */
static void finish(printer *p, const char *close) {
  flush(p);
  p->space = 0;
  if (!p->col) return;
  color(p, 0);
  if (p->style == PW_HTML) { raw(p, close); p->col = 0; } else newline(p);
}

/* Opens a paragraph of a kind and returns what will close it. */
static const char *begin(printer *p, pw_u32 kind, pw_u32 before) {
  int i;
  if (p->style == PW_HTML) {
    raw(p, kind == S1 || kind == MS ? "<h3>" : kind == S2 ? "<h4>" : kind == R ? "<p class=\"r\">"
      : kind == Q1 || kind == LI1 ? "<p class=\"q\">" : kind == Q2 || kind == LI2 ? "<p class=\"u\">"
      : kind == QA || kind == PC ? "<p class=\"c\">" : "<p>");
    return kind == S1 || kind == MS ? "</h3>\n" : kind == S2 ? "</h4>\n" : "</p>\n";
  }
  if (before && before != S1 && before != S2 && before != R && (kind == P || kind == S1 || kind == S2 || kind == MS || kind == QA)) newline(p);
  p->indent = kind == Q1 || kind == LI1 ? 2 : kind == Q2 || kind == LI2 ? 4 : 0;
  if (p->width && p->width < 30) p->indent /= 2;
  for (i = 0; i < p->indent; i++) { p->out(p->me, " ", 1); p->col++; }
  return "";
}

static void verse_number(printer *p, int verse, int after) {
  int red = p->red;
  if (after) put(p, ' ');
  flush(p);
  p->red = 0;
  if (p->style == PW_HTML) {
    if (p->space) p->out(p->me, " ", 1);
    p->space = 0;
    color(p, 0);
    raw(p, "<sup>");
    number(p, verse);
    flush(p);
    raw(p, "</sup>");
  } else {
    number(p, verse);
    put(p, ' ');
  }
  p->red = red;
}

/* Prints verses `first` to `last`, or everything when `last` is 0. */
static void chapter(printer *p, int n, int first, int last) {
  cursor c;
  int verse = 0, note = 0, after = 0, glue = 0, opened = 0, here;
  pw_u32 kind = 0, before = 0, id;
  const char *close = "";
  open_at(&c, n);
  while ((id = next(&c)) != END) {
    if (id >= FIRST_WORD) {
      unsigned len;
      const unsigned char *w = word(id, &len);
      int is = letter(w);
      if (note) continue;
      here = !last || (verse >= first && verse <= last && (kind < S1 || kind == LF || kind == PC));
      if (here) {
        if (!opened) { close = begin(p, kind, before); opened = 1; before = kind; }
        if (is && after && !glue) put(p, ' ');
        text(p, w, len);
      }
      after = is;
      glue = 0;
      continue;
    }
    switch (id) {
    case GLUE: glue = 1; break;
    case NOTE_ON: note = 1; break;
    case NOTE_OFF: note = 0; break;
    case RED_ON: case RED_OFF: flush(p); p->red = id == RED_ON; break;
    case SKIP: verse++; break;
    case VERSE:
      verse++;
      if (last && (verse < first || verse > last)) break;
      if (!opened) { close = begin(p, kind, before); opened = 1; before = kind; }
      if (first != last || !last) { verse_number(p, verse, after); after = 0; }
      break;
    default:
      finish(p, close);
      kind = id;
      opened = after = 0;
      if (kind == BLANK && p->style != PW_HTML && !last) { newline(p); before = S1; }
    }
  }
  finish(p, close);
}

void pw_chapter(int n, int first, int last, int style, int width, pw_out out, void *me) {
  printer p;
  if (n < 0 || n >= PW_CHAPTERS) return;
  start(&p, style, width, out, me);
  chapter(&p, n, first, last);
}

static void title(printer *p, int n, int verse, int last) {
  int k = pw_book_of(n), one = pw_first_chapter(k + 1) - pw_first_chapter(k) == 1;
  if (p->style == PW_HTML) raw(p, "<h3>");
  str(p, k == 18 ? "Psalm" : names[k]);
  if (!one) { put(p, ' '); number(p, n - pw_first_chapter(k) + 1); }
  if (verse) {
    put(p, one ? ' ' : ':');
    number(p, verse);
    if (last > verse) { put(p, '-'); number(p, last); }
  }
  finish(p, "</h3>\n");
}

/* ---- Searching ---- */

#if PW_SEARCH
#define MOST_WORDS (PW_WORDS + 1)
/* Four bits for every word of the Bible: which of up to four words it matches. */
static unsigned char match[MOST_WORDS / 2];

/* The next letter as search compares it, or 0 at the end: lowercase, no accents or apostrophes. */
static int fold(const unsigned char *s, unsigned n, unsigned *i) {
  while (*i < n) {
    int c = PW_READ8(s + *i);
    if (c < 0x80) { ++*i; if (c == '\'') continue; return low(c); }
    if (c == 0xE2) { *i += 3; continue; }
    *i += 2;
    return c == 0xC4 ? 'e' : c == 0xC5 ? 'o' : c;
  }
  return 0;
}

void pw_find(const char *q, pw_hit hit, void *me) {
  unsigned i, k = 0;
  pw_u32 id, all;
  int n, pass;
  for (i = 0; i < sizeof match; i++) match[i] = 0;
  while (*q && k < 4) {
    unsigned len = 0;
    while (*q && !((low(*q) >= 'a' && low(*q) <= 'z') || (*q >= '0' && *q <= '9'))) q++;
    while ((low(q[len]) >= 'a' && low(q[len]) <= 'z') || (q[len] >= '0' && q[len] <= '9') || q[len] == '\'') len++;
    if (!len) break;
    for (id = FIRST_WORD; id < PW_WORDS && id < MOST_WORDS; id++) {
      unsigned m, a = 0, b = 0;
      const unsigned char *w = word(id, &m);
      int c;
      while ((c = fold((const unsigned char *)q, len, &a)) && c == fold(w, m, &b)) {}
      if (!c && (len >= 4 || !fold(w, m, &b))) match[id / 2] |= (unsigned char)(1u << k << (id & 1) * 4);
    }
    q += len;
    k++;
  }
  if (!k) return;
  all = (1u << k) - 1;
  /* First the verses with the words side by side, then those with them anywhere. */
  for (pass = 0; pass < (k > 1 ? 2 : 1); pass++) {
    for (n = 0; n < PW_CHAPTERS; n++) {
      cursor c;
      pw_u32 seen = 0;
      unsigned run = 0;
      int verse = 0, off = 0, head = 0, together = 0;
      open_at(&c, n);
      do {
        id = next(&c);
        if (id >= FIRST_WORD) {
          pw_u32 m;
          if (off || head || id >= MOST_WORDS) continue;
          m = match[id / 2] >> (id & 1) * 4 & 15;
          if (m) {
            seen |= m;
            run = m >> run & 1 ? run + 1 : m & 1;
            if (run == k) { together = 1; run = 0; }
          } else if (run) {
            unsigned len;
            if (letter(word(id, &len))) run = 0;
          }
        } else if (id == NOTE_ON) off = 1;
        else if (id == NOTE_OFF) off = 0;
        else if (id == VERSE || id == SKIP || id == END) {
          if (seen == all && together != pass && !hit(me, n, verse)) return;
          seen = 0;
          run = 0;
          together = 0;
          verse++;
        } else if (id >= P) head = id == S1 || id == S2 || id == R || id == MS || id == QA;
      } while (id != END);
    }
  }
}

typedef struct { printer *p; int count; } finder;
static int show_hit(void *me, int n, int verse) {
  finder *f = (finder *)me;
  if (++f->count > 20) { str(f->p, "More than 20 verses. Add a word to narrow it down."); finish(f->p, ""); return 0; }
  title(f->p, n, verse, 0);
  chapter(f->p, n, verse, verse);
  if (f->p->style != PW_HTML) newline(f->p);
  return 1;
}
#endif

/* ---- Commands ---- */

static const char *skip(const char *s) { while (*s == ' ' || *s == '.') s++; return s; }
static const char *digits(const char *s, int *n) {
  *n = 0;
  while (*s >= '0' && *s <= '9') { if (*n < 1000) *n = *n * 10 + (*s - '0'); s++; }
  return s;
}

void pw_command(const char *line, int style, int width, pw_out out, void *me) {
  printer p;
  const char *s = skip(line), *q;
  int book, n, verse = 0, last = 0, chapters, i;
  start(&p, style, width, out, me);
  if (!*s) return;
  if (begins("help", s, 4, 1) || *s == '?') {
    str(&p, "Type a place, such as john 3 or ps 23:1-3. find living water: search. books: list the books.");
    finish(&p, "");
    return;
  }
  if (begins("books", s, 5, 1)) {
    for (i = 0; i < 66; i++) { str(&p, names[i]); str(&p, i < 65 ? ", " : "."); }
    finish(&p, "");
    return;
  }
#if PW_SEARCH
  if (begins("find", s, 4, 1) && s[4] == ' ') {
    finder f;
    f.p = &p;
    f.count = 0;
    pw_find(s + 5, show_hit, &f);
    if (!f.count) { str(&p, "No verse has those words."); finish(&p, ""); }
    return;
  }
#endif
  q = s;
  if (*q >= '1' && *q <= '3') q++;
  while (*q == ' ' || *q == '.' || (low(*q) >= 'a' && low(*q) <= 'z')) q++;
  book = pw_find_book(s, (unsigned)(q - s));
  q = digits(q, &n);
  if (book < 0) { str(&p, "Type a place, such as john 3:16, or help."); finish(&p, ""); return; }
  chapters = pw_first_chapter(book + 1) - pw_first_chapter(book);
  if (!n) n = 1;
  else if (chapters == 1 && *q != ':') { verse = n; n = 1; }
  if (n > chapters) {
    str(&p, names[book]); str(&p, " has "); number(&p, chapters); str(&p, " chapters.");
    finish(&p, "");
    return;
  }
  if (*q == ':') q = digits(q + 1, &verse);
  last = verse;
  if (verse && *q == '-') { digits(q + 1, &last); if (last < verse) last = verse; }
  title(&p, pw_first_chapter(book) + n - 1, verse, last);
  if (!verse && style != PW_HTML) newline(&p);
  chapter(&p, pw_first_chapter(book) + n - 1, verse, last);
}
