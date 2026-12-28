/* Stream one chapter from flash for each page. The only display memory belongs to
 * the driver. See bare-arm/ for a complete example of the four callbacks. */
#include "power.h"

#ifndef COLS
#define COLS 20
#endif
#ifndef ROWS
#define ROWS 4
#endif
#if COLS < 1 || ROWS < 1
#error The display must have at least one row and one column
#endif

extern void screen_clear(void);
extern void screen_put(int row, int col, char c);
extern void screen_done(void);
/* 0 turns a page, 1 skips to the next book. Optionally return -1 for back. */
extern int button(void);

struct view { int skip, row, col, spaces; };

static void show(void *me, const char *s, unsigned n) {
  struct view *v = me;
  while (n--) {
    char c = *s++;
    if (c == '\r') continue;
    if (c == '\n') {
      if (v->col) v->row++;
      v->col = v->spaces = 0;
      continue;
    }
    if (c == ' ') { v->spaces++; continue; }
    /* The chapter printer wraps whole words. Names and indented poetry can
     * still exceed the display. Carry every character onto the next row. */
    if (v->col + v->spaces >= COLS) {
      if (v->col) v->row++;
      v->col = 0;
      v->spaces = 0;
    }
    v->col += v->spaces;
    v->spaces = 0;
    if (v->row >= v->skip && v->row < v->skip + ROWS)
      screen_put(v->row - v->skip, v->col, c);
    v->col++;
  }
}

/* A negative page counts the previous chapter without touching the display. */
static int pages(int chapter, int page) {
  struct view v;
  v.skip = page * ROWS;
  v.row = v.col = v.spaces = 0;
  pw_chapter(chapter, 0, 0, PW_PLAIN, COLS, show, &v);
  return (v.row + (v.col != 0) + ROWS - 1) / ROWS;
}

static void turn(int key, int count, int *chapter, int *page) {
  if (key == -1) {
    if (*page) (*page)--;
    else {
      *chapter = (*chapter + PW_CHAPTERS - 1) % PW_CHAPTERS;
      *page = pages(*chapter, -1) - 1;
    }
  } else if (key) {
    *chapter = pw_first_chapter((pw_book_of(*chapter) + 1) % 66);
    *page = 0;
  } else if (*page + 1 < count) (*page)++;
  else {
    *chapter = (*chapter + 1) % PW_CHAPTERS;
    *page = 0;
  }
}

/* Never returns. Starts at John 1, a good place to meet Jesus. */
void toaster(void) {
  int chapter = pw_first_chapter(42), page = 0;
  for (;;) {
    int count;
    screen_clear();
    count = pages(chapter, page);
    screen_done();
    turn(button(), count, &chapter, &page);
  }
}
