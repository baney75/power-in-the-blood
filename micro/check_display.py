"""Run python3 micro/check_display.py after ./build.sh micro. Only the host test stores a chapter."""
from pathlib import Path
import os
import subprocess
import tempfile

test = r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "toaster.c"

static char grid[ROWS][COLS], expected[65536];
static unsigned used;
void screen_clear(void) { memset(grid, ' ', sizeof grid); }
void screen_done(void) {}
int button(void) { return 0; }
void screen_put(int r, int c, char ch) {
  assert(r >= 0 && r < ROWS && c >= 0 && c < COLS);
  assert(grid[r][c] == ' ');
  grid[r][c] = ch;
}
static void collect(void *unused, const char *s, unsigned n) {
  (void)unused;
  while (n--) {
    if (*s > ' ') {
      assert(used < sizeof expected);
      expected[used++] = *s;
    }
    s++;
  }
}
int main(void) {
  int n, chapter = 0, page = 0, count, r, c, k;
  unsigned i, start;
  long total = 0;
  for (n = 0; n < PW_CHAPTERS; n++) {
    assert(chapter == n && !page);
    i = used = 0;
    pw_chapter(n, 0, 0, PW_PLAIN, 0, collect, 0);
    do {
      start = i;
      screen_clear();
      count = pages(chapter, page);
      assert(page < count);
      for (r = 0; r < ROWS; r++) for (c = 0; c < COLS; c++) if (grid[r][c] != ' ') {
        assert(i < used && grid[r][c] == expected[i]);
        i++;
      }
      assert(i > start);
      turn(0, count, &chapter, &page);
    } while (chapter == n);
    assert(i == used);
    total += i;
    turn(-1, 0, &chapter, &page);
    assert(chapter == n && page == count - 1);
    turn(0, count, &chapter, &page);
  }
  assert(!chapter && !page);
  for (k = 0; k < 66; k++) {
    assert(chapter == pw_first_chapter(k));
    turn(0, 2, &chapter, &page);
    assert(page == 1);
    turn(-1, 2, &chapter, &page);
    assert(!page && chapter == pw_first_chapter(k));
    turn(1, 2, &chapter, &page);
  }
  assert(!chapter && !page);
  printf("%d x %d, %d chapters, %ld non-space characters in order\n", COLS, ROWS, PW_CHAPTERS, total);
  return 0;
}
"""

with tempfile.TemporaryDirectory() as folder:
    work = Path(folder)
    (work/"check.c").write_text(test)
    cc = [os.environ.get("CC", "cc"), "-std=c89", "-O3", "-DPW_SEARCH=0", "-Imicro", "-Ibuild/micro"]
    subprocess.run(cc + ["-c", "micro/power.c", "-o", work/"power.o"], check=True)
    for cols, rows in ((20, 4), (16, 2), (8, 1)):
        subprocess.run(cc + [f"-DCOLS={cols}", f"-DROWS={rows}", "-pedantic-errors",
                             work/"check.c", work/"power.o", "-o", work/"check"], check=True)
        subprocess.run([work/"check"], check=True)
