/* The pages a board serves to anyone who joins its Wi-Fi. See book.h. */
#include "book.h"
#include "look.h"

enum { ELSEWHERE, HOME, BOOK, CHAPTER, FIND, KEEP_WEB, KEEP_TEXT };

typedef struct { pw_out out; void *me; } to;
static void say(const to *t, const char *s) {
  unsigned n = 0;
  while (s[n]) n++;
  t->out(t->me, s, n);
}
static void num(const to *t, unsigned long v) {
  char b[12];
  int i = 12;
  do b[--i] = (char)('0' + v % 10); while (v /= 10);
  t->out(t->me, b + i, (unsigned)(12 - i));
}
static void link(const to *t, const char *path, int n) { say(t, "<a href='"); say(t, path); num(t, (unsigned long)n); say(t, "'>"); }
static void name(const to *t, int c) {
  int k = pw_book_of(c);
  say(t, k == 18 ? "Psalm" : pw_book_name(k));
  if (pw_first_chapter(k + 1) - pw_first_chapter(k) > 1) { say(t, " "); num(t, (unsigned long)(c - pw_first_chapter(k) + 1)); }
}

/* ---- Reading a request ---- */

static int digit(int c) { return c >= '0' && c <= '9'; }
static int hex(int c) { return digit(c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static int same(const char *s, const char *start) { while (*start) if (*s++ != *start++) return 0; return 1; }

/* A number after a letter, if it's the whole path and under `most`; otherwise -1. */
static int number(const char *s, int most) {
  int n = 0;
  if (!digit(*s)) return -1;
  while (digit(*s) && n < 10000) n = n * 10 + *s++ - '0';
  return (*s == ' ' || !*s || *s == '?') && n < most ? n : -1;
}

void pw_ask(pw_visit *v, const char *line, const char *host) {
  const char *p = line + 5;
  unsigned i = 0;
  v->kind = ELSEWHERE;
  v->part = v->n = 0;
  v->host = host;
  v->words[0] = 0;
  if (!same(line, "GET /")) return;
  if (*p == ' ' || !*p || *p == '?') v->kind = HOME;
  else if (*p == 'b' && (v->n = number(p + 1, 66)) >= 0) v->kind = BOOK;
  else if (*p == 'c' && (v->n = number(p + 1, PW_CHAPTERS)) >= 0) v->kind = CHAPTER;
  else if (same(p, "bible.html")) v->kind = KEEP_WEB;
  else if (same(p, "bible.txt")) v->kind = KEEP_TEXT;
  else if (same(p, "f?q=")) {
    /* What a form sends, with its own spelling undone. */
    for (p += 4; *p && *p != ' ' && *p != '&' && i < sizeof v->words - 1; p++) {
      int c = *p == '+' ? ' ' : (unsigned char)*p;
      if (c == '%' && hex(p[1]) >= 0 && hex(p[2]) >= 0) { c = hex(p[1]) * 16 + hex(p[2]); p += 2; }
      v->words[i++] = (char)(c < ' ' ? ' ' : c);
    }
    v->words[i] = 0;
    v->kind = FIND;
  }
}

/* ---- The pages ---- */

static void home(const to *t) {
  int k;
  say(t, "<h1><span class=w>&#10013;</span><br>The Holy Bible</h1><p class=c>Berean Standard Bible</p>"
         "<form action=/f class=c><input name=q placeholder='john 3:16, or words to find'> <button>Go</button></form><nav>");
  for (k = 0; k < 66; k++) {
    if (k == 39) say(t, "</nav><hr><nav>");
    link(t, "/b", k); say(t, pw_book_name(k)); say(t, "</a> ");
  }
  say(t, "</nav><hr><p class=c>Take it with you. It works without this Wi-Fi, and it's free to pass on.</p>"
         "<a class='k c' href=/bible.html download='The Holy Bible.html'>Save the whole Bible</a>"
         "<p class='r c'>5 MB. If nothing happens, open <b>");
}
static void book(const to *t, int k) {
  int c;
  say(t, "<nav><a href=/>Books</a></nav><h2>"); say(t, pw_book_name(k)); say(t, "</h2><nav>");
  for (c = pw_first_chapter(k); c < pw_first_chapter(k + 1); c++) { link(t, "/c", c); num(t, (unsigned long)(c - pw_first_chapter(k) + 1)); say(t, "</a> "); }
  say(t, "</nav>");
}
static void arrows(const to *t, int c) {
  say(t, "<nav>");
  if (c > 0) { link(t, "/c", c - 1); say(t, "&larr; "); name(t, c - 1); say(t, "</a> "); }
  say(t, "<a href=/>Books</a> ");
  if (c < PW_CHAPTERS - 1) { link(t, "/c", c + 1); name(t, c + 1); say(t, " &rarr;</a>"); }
  say(t, "</nav>");
}

#if PW_SEARCH
typedef struct { const to *t; int n; } hits;
static int hit(void *me, int c, int verse) {
  hits *h = (hits *)me;
  if (h->n++ == 50) { say(h->t, "<p class=r>There are more. Add a word to narrow it down.</p>"); return 0; }
  say(h->t, "<h3>"); link(h->t, "/c", c); name(h->t, c); say(h->t, ":"); num(h->t, (unsigned long)verse); say(h->t, "</a></h3>");
  pw_chapter(c, verse, verse, PW_HTML, 0, h->t->out, h->t->me);
  return 1;
}
#endif
static void find(const to *t, const char *q) {
  /* A place, if it starts with a book and then has a number; otherwise words. */
  unsigned n = digit(*q) ? 1 : 0;
  say(t, "<nav><a href=/>Books</a></nav>");
  while (q[n] && !digit(q[n])) n++;
  if ((q[n] || !PW_SEARCH) && pw_find_book(q, n) >= 0) { say(t, "<p>"); pw_command(q, PW_HTML, 0, t->out, t->me); return; }
#if PW_SEARCH
  {
    hits h;
    h.t = t; h.n = 0;
    pw_find(q, hit, &h);
    if (!h.n) say(t, "<p>No verse has those words.</p>");
  }
#endif
}

int pw_answer(pw_visit *v, pw_out out, void *me) {
  to t;
  t.out = out; t.me = me;
  if (v->kind == KEEP_WEB || v->kind == KEEP_TEXT) {
    int f = v->kind == KEEP_WEB ? PW_WEB_FILE : PW_TEXT_FILE;
    if (!v->part) {
      say(&t, "HTTP/1.1 200 OK\r\nContent-Type: "); say(&t, f == PW_WEB_FILE ? "text/html" : "text/plain");
      say(&t, "; charset=utf-8\r\nContent-Disposition: attachment; filename=\"The Holy Bible"); say(&t, f == PW_WEB_FILE ? ".html" : ".txt");
      say(&t, "\"\r\nContent-Length: "); num(&t, pw_file_size(f)); say(&t, "\r\nConnection: close\r\n\r\n");
    }
    pw_part(f, v->part++, out, me);
    return v->part < PW_PARTS;
  }
  if (v->kind == ELSEWHERE) {
    /* A phone checking for the internet asks for some page of its own. Sending it here instead is
     * what makes the "sign in to network" window open, with the Bible in it. */
    say(&t, "HTTP/1.1 302 Found\r\nLocation: http://"); say(&t, v->host); say(&t, "/\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    return 0;
  }
  say(&t, "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nConnection: close\r\nCache-Control: max-age=600\r\n\r\n" PAGE "</style>");
  if (v->kind == HOME) { home(&t); say(&t, "http://"); say(&t, v->host); say(&t, "</b> in your browser and press it there.</p>"); }
  else if (v->kind == BOOK) book(&t, v->n);
  else if (v->kind == FIND) find(&t, v->words);
  else {
    arrows(&t, v->n);
    say(&t, "<h2>"); name(&t, v->n); say(&t, "</h2>");
    pw_chapter(v->n, 0, 0, PW_HTML, 0, out, me);
    arrows(&t, v->n);
  }
  return 0;
}
