/* What the web page calls. */
#include "sheet.h"
#include "press.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define OUT(name) __attribute__((export_name(name)))
__attribute__((import_module("env"), import_name("tell"))) void tell(uint32_t done, uint32_t all);

static format page; static int have, bits;
static int16_t *belief;
static uint8_t *file; static size_t file_size;
static float result[12];

OUT("take") void *take(size_t n) { return malloc(n); }
OUT("give") void give(void *p) { free(p); }
OUT("again") void again(void) { have = 0; free(belief); belief = 0; }

/* One picture, 4 bytes to a pixel. Ink is judged by green and blue, so that red ink counts as black.
 * result: tiles read, marks found, pixels to a cell, how clear, which sheet, sheets, how much of what is needed we have */
OUT("see") float *see(uint8_t *rgba, int w, int h) {
  sight s; const hint *seen_; int n, i;
  uint8_t *gray = rgba;
  for (i = 0; i < w * h; i++) gray[i] = (uint8_t)((2 * rgba[i * 4 + 1] + rgba[i * 4 + 2]) / 3);
  memset(result, 0, sizeof result);
  n = look(gray, w, h, w, &s);
  result[0] = (float)s.tiles; result[1] = (float)s.placed; result[2] = s.cell; result[3] = s.quality; result[4] = (float)s.f.sheet; result[5] = (float)s.f.sheets;
  if (n) {
    format f = s.f; f.sheet = 0;
    if (!have || memcmp(&f, &page, sizeof f)) { /* a new document */
      page = f; bits = code_bits(&f); have = 1;
      belief = realloc(belief, (size_t)bits * 2); memset(belief, 0, (size_t)bits * 2);
    }
    n = seen(&seen_);
    for (i = 0; i < n; i++) {
      int v = belief[seen_[i].bit] + (int)lrintf(seen_[i].belief * 4);
      belief[seen_[i].bit] = (int16_t)(v > 60 ? 60 : v < -60 ? -60 : v);
    }
  }
  if (have) {
    static float worth[61]; double sum = 0;
    if (worth[60] == 0) for (i = 0; i <= 60; i++) { float l = i / 4.f, p = 1 / (1 + expf(l)); worth[i] = 1 + p * log2f(p) + (1 - p) * log2f(1 - p); }
    for (i = 0; i < bits; i++) sum += worth[abs(belief[i])];
    result[6] = (float)(sum / ((double)page.groups * Z));
  }
  return result;
}
OUT("tiles") const uint8_t *tiles(void) { return tiles_seen(); }
OUT("across") int across(void) { return page.across - 1; }
OUT("down") int down(void) { return page.down - 1; }

/* Tries to repair what we have into the file. Returns its size, or 0 if it needs more pictures. */
OUT("mend") size_t mend(void) {
  code *c; int16_t *b; int8_t *notes; int unhappy = 0, i; uint8_t *raw, *one; uint32_t head[3]; size_t n = 0;
  if (!have) return 0;
  c = code_new(page.groups * Z, bits);
  b = malloc((size_t)bits * 2); notes = malloc(code_notes(c));
  if (b && notes) {
    memcpy(b, belief, (size_t)bits * 2);
    code_decode(c, b, notes, 200, &unhappy);
    free(notes); notes = 0;
    if (unhappy < 4000) { /* the checksum has the last word */
      one = malloc(c->k); raw = calloc(c->k / 8, 1);
      for (i = 0; i < c->k; i++) one[i] = b[i] < 0;
      scramble(one, c->k);
      for (i = 0; i < c->k; i++) raw[i / 8] |= one[i] << (i % 8);
      memcpy(head, raw, 12);
      if (!memcmp(head, "PAGE", 4) && head[1] <= (uint32_t)c->k / 8 - 12 && crc32(raw + 12, head[1]) == head[2]) {
        n = head[1]; free(file); file = malloc(n); memcpy(file, raw + 12, n); file_size = n;
      }
      free(one); free(raw);
    }
  }
  free(notes); free(b); code_free(c);
  return n;
}
OUT("file") const uint8_t *the_file(void) { return file; }

/* The words. Takes a while, and calls tell() as it goes. */
static size_t text_size;
OUT("words") char *words(const uint8_t *in, size_t n) { return bible_text(in, n, &text_size, tell); }
OUT("words_size") size_t words_size(void) { return text_size; }

/* A new page from the same file. */
OUT("draw") uint8_t *draw(const uint8_t *in, size_t n, int sheet, int sheets, int big) {
  format f = {30, 38, 0, 1, 0}; uint8_t *b, *out;
  if (big) { f.across = 15; f.down = 19; }
  f.sheets = sheets; b = pages_bits(&f, in, n);
  if (!b) return 0;
  f.sheet = sheet;
  out = malloc((size_t)(sheet_width(&f) + 7) / 8 * sheet_height(&f));
  page_draw(&f, b, out); free(b);
  return out;
}
