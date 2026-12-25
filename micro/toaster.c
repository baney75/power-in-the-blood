/* The whole Bible on a toaster, a microwave, a thermostat or anything else with a little text screen
 * and two buttons. It uses a few hundred bytes of memory: a page is found by printing the chapter and
 * keeping only the rows that show. You supply the four functions below for your screen and buttons.
 * bare-arm/ is a finished example. */
#include "power.h"

#ifndef COLS
#define COLS 20
#define ROWS 4
#endif

extern void screen_clear(void);
extern void screen_put(int row, int col, char c);
extern void screen_done(void);
/* Waits for a press: 0 turns the page, 1 goes to the next book. */
extern int button(void);

struct view { int skip, row, col; };

static void show(void *me, const char *s, unsigned n) {
  struct view *v = me;
  while (n--) {
    char c = *s++;
    if (c == '\r') continue;
    if (c == '\n') { v->row++; v->col = 0; continue; }
    if (v->row >= v->skip && v->row < v->skip + ROWS && v->col < COLS) screen_put(v->row - v->skip, v->col, c);
    v->col++;
  }
}

/* Never returns. Starts at John 1, a good place to meet Jesus. */
void toaster(void) {
  int chapter = pw_first_chapter(42), page = 0;
  for (;;) {
    struct view v;
    v.skip = page * ROWS;
    v.row = v.col = 0;
    screen_clear();
    pw_chapter(chapter, 0, 0, PW_PLAIN, COLS, show, &v);
    screen_done();
    if (button()) {
      int book = (pw_book_of(chapter) + 1) % 66;
      chapter = pw_first_chapter(book);
      page = 0;
    } else if ((page + 1) * ROWS < v.row) page++;
    else {
      chapter = (chapter + 1) % PW_CHAPTERS;
      page = 0;
    }
  }
}
