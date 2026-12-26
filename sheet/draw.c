/* Puts a file on pages: bits, repairs, marks. */
#include "sheet.h"
#include <stdlib.h>
#include <string.h>

uint32_t crc32(const uint8_t *p, size_t n) {
  uint32_t c = ~0u; int i;
  while (n--) for (c ^= *p++, i = 0; i < 8; i++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
  return ~c;
}
/* The bits are scrambled so that no data makes a pattern that looks like a mark. */
void scramble(uint8_t *bits, int k) {
  uint32_t x = 0x1234567;
  while (k--) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; *bits++ ^= x & 1; }
}
/* Every bit of the code for this file, one to a byte; 0 if it doesn't fit on f->sheets pages. Sets f->groups. */
uint8_t *pages_bits(format *f, const uint8_t *file, size_t n) {
  uint32_t head[3]; uint8_t *data, *bits; code *c; int i;
  f->groups = (int)(((n + 12) * 8 + Z - 1) / Z);
  if ((int64_t)f->groups * Z >= code_bits(f) * .97) return 0;
  data = calloc(f->groups, Z / 8);
  memcpy(head, "PAGE", 4); head[1] = (uint32_t)n; head[2] = crc32(file, n);
  memcpy(data, head, 12); memcpy(data + 12, file, n);
  c = code_new(f->groups * Z, code_bits(f));
  bits = malloc(c->n);
  for (i = 0; i < c->k; i++) bits[i] = data[i / 8] >> (i % 8) & 1;
  scramble(bits, c->k);
  code_encode(c, bits);
  code_free(c); free(data);
  return bits;
}
/* Page f->sheet as a picture, one bit to a cell, 1 for ink, each row starting on a new byte. */
void page_draw(const format *f, const uint8_t *bits, uint8_t *out) {
  int w = sheet_width(f), h = sheet_height(f), stride = (w + 7) / 8, x, y;
  int32_t *map = malloc((size_t)w * h * 4);
  uint64_t word = format_pack(f);
  cell_map(f, map);
  memset(out, 0, (size_t)stride * h);
  for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
    int32_t b = map[y * w + x]; int cx = x % PITCH, cy = y % PITCH, on = 0, row = y / PITCH, col = x / PITCH;
    if (b >= 0) on = bits[b];
    else if (cy < MARK && cx < MARK) on = cx >= 2 && cx < 7 && cy >= 2 && cy < 7;
    else if (cy < MARK && cx < MARK + TAG_W) { int t = cy * TAG_W + cx - MARK; on = t < WHERE ? place_word(row, col) >> t & 1 : word >> ((row * 3 + col) % PIECES * 9 + t - WHERE) & 1; }
    if (on) out[y * stride + x / 8] |= 128 >> x % 8;
  }
  free(map);
}
