/* The whole Berean Standard Bible for chips with no operating system.
 *
 * About 1.6 MB of flash and under 1 KB of RAM (10 KB with search). Plain C89: no files, no malloc, no
 * floating point, either byte order. Give it a line of text and a function that takes characters:
 *
 *     static void out(void *me, const char *s, unsigned n) { uart_write(s, n); }
 *     pw_command("john 3:16", PW_COLOR, 80, out, 0);
 *
 * tables.h holds the text, unpacked just enough to read straight from flash. `build.sh micro` makes it. */
#ifndef POWER_H
#define POWER_H

#ifdef __cplusplus
extern "C" {
#endif

/* Set to 0 to save the 9 KB of RAM that searching needs. */
#ifndef PW_SEARCH
#define PW_SEARCH 1
#endif

/* How to write the words of Christ and everything around them. */
enum {
  PW_PLAIN, /* ASCII only, His words as they are: for displays with a tiny font */
  PW_BOLD,  /* bold escapes: for terminals with no color */
  PW_COLOR, /* red escapes and UTF-8 */
  PW_HTML   /* paragraphs of HTML, with <b class="w"> around His words */
};

typedef void (*pw_out)(void *me, const char *s, unsigned n);

/* Runs one command and prints the answer: a place ("john 3", "1 cor 13:4-7"), "find living water",
 * "books", or "help". `width` is the screen's in characters, or 0 not to wrap. */
void pw_command(const char *line, int style, int width, pw_out out, void *me);

/* Chapters count from 0 to PW_CHAPTERS - 1 through the whole Bible, books from 0 to 65. */
#define PW_CHAPTERS 1189
int pw_first_chapter(int book);
int pw_book_of(int chapter);
const char *pw_book_name(int book);
/* The book a name or short form means, or -1. */
int pw_find_book(const char *name, unsigned n);

/* Prints a chapter, or verses `first` to `last` of it when `last` isn't 0. */
void pw_chapter(int chapter, int first, int last, int style, int width, pw_out out, void *me);

/* Calls `hit` with every verse that has all the words, in order, until it returns 0. */
typedef int (*pw_hit)(void *me, int chapter, int verse);
void pw_find(const char *words, pw_hit hit, void *me);

#ifdef __cplusplus
}
#endif
#endif
