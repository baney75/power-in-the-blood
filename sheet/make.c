/* make DATA OUT SHEETS [big] puts a file on that many pages: OUT-1.pbm and so on, one pixel to a cell.
 * With `big` there are a quarter as many cells to a page, to be printed twice as large. */
#include "sheet.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
  format f = {30, 38, 0, 1, 0};
  FILE *in = argc >= 4 ? fopen(argv[1], "rb") : 0;
  long n; uint8_t *data, *bits, *page; int w, h;
  if (!in) { fprintf(stderr, "make DATA OUT SHEETS [big]\n"); return 1; }
  fseek(in, 0, SEEK_END); n = ftell(in); rewind(in);
  data = malloc(n);
  if (fread(data, 1, n, in) != (size_t)n) return 1;
  f.sheets = atoi(argv[3]);
  if (argc > 4) { f.across = 15; f.down = 19; }
  bits = pages_bits(&f, data, n);
  if (!bits) { fprintf(stderr, "%ld bytes is too much for %d page(s)\n", n, f.sheets); return 1; }
  w = sheet_width(&f); h = sheet_height(&f);
  page = malloc((size_t)(w + 7) / 8 * h);
  for (f.sheet = 0; f.sheet < f.sheets; f.sheet++) {
    char name[500]; FILE *out;
    page_draw(&f, bits, page);
    snprintf(name, sizeof name, "%s-%d.pbm", argv[2], f.sheet + 1);
    out = fopen(name, "wb");
    fprintf(out, "P4\n%d %d\n", w, h);
    fwrite(page, 1, (size_t)(w + 7) / 8 * h, out);
    fclose(out);
  }
  printf("%ld bytes on %d page(s), %d x %d cells, %.0f%% of it for repairs\n", n, f.sheets, w, h, 100. * (code_bits(&f) - (int64_t)f.groups * Z) / code_bits(&f));
  return 0;
}
