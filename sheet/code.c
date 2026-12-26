/* The page layout and its error-correcting code. */
#include "sheet.h"
#include <stdlib.h>
#include <string.h>

static uint64_t mix(uint64_t x) {
  x += 0x9E3779B97F4A7C15ull;
  x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
  x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
  return x ^ (x >> 31);
}

int sheet_width(const format *f) { return (f->across - 1) * PITCH + MARK; }
int sheet_height(const format *f) { return (f->down - 1) * PITCH + MARK; }

static unsigned crc16(uint64_t v, int bits) {
  unsigned c = 0xFFFF;
  int i;
  for (i = bits - 1; i >= 0; i--) {
    unsigned b = (unsigned)(v >> i & 1) ^ (c >> 15);
    c = (c << 1 & 0xFFFF) ^ (b ? 0x1021 : 0);
  }
  return c;
}
uint64_t format_pack(const format *f) {
  uint64_t v = (uint64_t)1 << 44 | (uint64_t)f->across << 37 | (uint64_t)f->down << 30 | (uint64_t)(f->groups & 0xFFFF) << 14
    | (uint64_t)f->sheet << 7 | (uint64_t)f->sheets;
  return v << 16 | crc16(v, 47);
}
int format_unpack(uint64_t w, format *f) {
  uint64_t v = w >> 16;
  if (crc16(v, 47) != (w & 0xFFFF) || v >> 44 != 1) return 0;
  f->across = v >> 37 & 127;
  f->down = v >> 30 & 127;
  f->groups = v >> 14 & 0xFFFF;
  f->sheet = v >> 7 & 127;
  f->sheets = v & 127;
  return f->across > 1 && f->down > 1 && f->sheet < f->sheets && f->groups > 0
    && (int64_t)f->groups * Z < code_bits(f);
}
uint64_t place_word(int row, int col) { return mix((uint64_t)row * 1000 + col + 7) & (((uint64_t)1 << WHERE) - 1); }

int data_cells(const format *f) {
  return sheet_width(f) * sheet_height(f) - f->across * f->down * MARK * MARK - (f->across - 1) * f->down * MARK * TAG_W;
}
int code_bits(const format *f) { return (int)((int64_t)data_cells(f) * f->sheets / Z * Z); }

/* Neighbours on the page must be strangers in the code, so that a stain is spread over all of it. */
void cell_map(const format *f, int32_t *map) {
  int w = sheet_width(f), h = sheet_height(f), n = code_bits(f), x, y;
  int64_t at = f->sheet, step = (int64_t)(n * 0.6180339887);
  int64_t a, b;
  for (;; step++) { a = step; b = n; while (b) { int64_t t = a % b; a = b; b = t; } if (a == 1) break; }
  for (y = 0; y < h; y++) {
    for (x = 0; x < w; x++) {
      int cx = x % PITCH, cy = y % PITCH;
      if (cy < MARK && cx < MARK + TAG_W) { *map++ = -1; continue; }
      *map++ = at < n ? (int32_t)(at * step % n) : -1;
      at += f->sheets;
    }
  }
}

/* ---- The code: every check covers some data bits, itself and the check before (an "IRA" LDPC code).
 * The data bits go in groups of Z that share their connections, turned by one for each bit. ---- */

typedef struct { int group, layer, turn; } edge;

code *code_new(int k, int n) {
  code *c = calloc(1, sizeof *c);
  int groups = k / Z, m = n - k, q = m / Z, i, j, e = 0, heavy, big, *deck, *degree;
  double rate = (double)k / n;
  edge *es;
  uint64_t seed = 1;
  c->k = k; c->n = n; c->m = m; c->q = q;
  /* A few bits with many connections and the rest with three; the numbers follow DVB-S2. */
  big = rate > .82 ? 13 : 12;
  heavy = (int)(groups * (rate > .82 ? .10 : rate > .7 ? .112 : rate > .55 ? .2 : .333));
  degree = malloc(groups * sizeof *degree);
  for (i = 0; i < groups; i++) e += degree[i] = i < heavy ? big : 3;
  c->edges = e;
  es = malloc(e * sizeof *es);
  deck = malloc(e * sizeof *deck);
  for (i = 0; i < e; i++) deck[i] = i % q;
  for (i = e - 1; i > 0; i--) { int t, r = (int)((seed = mix(seed)) % (i + 1)); t = deck[i]; deck[i] = deck[r]; deck[r] = t; }
  /* No group may meet a layer twice. */
  for (i = 0, j = 0; i < groups; i++) {
    int a, b;
    for (a = 0; a < degree[i]; a++) {
      for (b = 0; b < a; b++) {
        if (deck[j + b] == deck[j + a] || abs(deck[j + b] - deck[j + a]) == 1) {
          int r = (int)((seed = mix(seed)) % e), t = deck[r];
          if (r >= j && r < j + degree[i]) { b = -1; continue; }
          if (r < j) { /* already placed: only swap if its own group stays clean */
            int g, lo = 0, x, bad = 0;
            for (g = 0; lo + degree[g] <= r; g++) lo += degree[g];
            for (x = lo; x < lo + degree[g]; x++) if (x != r && abs(deck[x] - deck[j + a]) <= 1) bad = 1;
            if (bad) { b = -1; continue; }
          }
          deck[r] = deck[j + a]; deck[j + a] = t; b = -1;
        }
      }
    }
    for (a = 0; a < degree[i]; a++) { es[j + a].group = i; es[j + a].layer = deck[j + a]; es[j + a].turn = (int)((seed = mix(seed)) % Z); }
    j += degree[i];
  }
  c->start = calloc(q + 2, sizeof *c->start);
  c->group = malloc(e * sizeof *c->group);
  c->turn = malloc(e * sizeof *c->turn);
  for (i = 0; i < e; i++) c->start[es[i].layer + 1]++;
  for (i = 0; i < q; i++) c->start[i + 1] += c->start[i];
  { int *fill = malloc(q * sizeof *fill);
    memcpy(fill, c->start, q * sizeof *fill);
    for (i = 0; i < e; i++) { int at = fill[es[i].layer]++; c->group[at] = es[i].group; c->turn[at] = es[i].turn; }
    free(fill); }
  free(es); free(deck); free(degree);
  return c;
}
void code_free(code *c) { if (c) { free(c->start); free(c->group); free(c->turn); free(c); } }

/* Check number t of layer r is check r + q * t, and covers bit (t + turn) % Z of each of its groups. */
void code_encode(const code *c, uint8_t *bits) {
  uint8_t *p = bits + c->k, *sum = calloc(c->m, 1), last = 0;
  int r, e, t;
  for (r = 0; r < c->q; r++)
    for (e = c->start[r]; e < c->start[r + 1]; e++)
      for (t = 0; t < Z; t++) sum[r * Z + t] ^= bits[c->group[e] * Z + (t + c->turn[e]) % Z];
  for (t = 0; t < Z; t++)
    for (r = 0; r < c->q; r++) last = p[r * Z + t] = last ^ sum[r * Z + t];
  free(sum);
}
size_t code_notes(const code *c) { return ((size_t)c->edges + 2 * c->q) * Z; }

/* One layer: Z checks side by side, each with `deg` neighbours whose beliefs sit in rows of `v`. */
enum { MOST = 64 };
int code_decode(const code *c, int16_t *belief, int8_t *notes, int rounds, int *unhappy) {
  static int16_t v[MOST][Z] __attribute__((aligned(64)));
  static int16_t least[Z], next[Z], sign[Z], low[Z], high[Z];
  int round, r, t, bad = 0, before_bad = 1 << 30;
  memset(notes, 0, code_notes(c));
  for (round = 1; round <= rounds; round++) {
    int8_t *note = notes;
    bad = 0;
    for (r = 0; r < c->q; r++) {
      int from = c->start[r], deg = c->start[r + 1] - from, d = deg + 2, i;
      int16_t *own = belief + c->k + r * Z, *before = r ? own - Z : belief + c->k + (c->q - 1) * Z;
      if (d > MOST) return -1;
      for (i = 0; i < deg; i++) {
        int16_t *g = belief + c->group[from + i] * Z;
        int turn = c->turn[from + i];
        memcpy(v[i], g + turn, (Z - turn) * sizeof *g);
        memcpy(v[i] + Z - turn, g, turn * sizeof *g);
      }
      memcpy(v[deg], own, sizeof v[0]);
      if (r) memcpy(v[deg + 1], before, sizeof v[0]);
      else { memcpy(v[deg + 1] + 1, before, sizeof v[0] - sizeof v[0][0]); v[deg + 1][0] = 2000; } /* nothing comes before the first */
      { int16_t odd[Z] = {0}; int s = 0;
        for (i = 0; i < d; i++) for (t = 0; t < Z; t++) odd[t] ^= v[i][t] < 0;
        for (t = 0; t < Z; t++) s += odd[t];
        bad += s; }
      for (t = 0; t < Z; t++) { least[t] = next[t] = 127; sign[t] = 0; }
      for (i = 0; i < d; i++) {
        const int8_t *o = note + i * Z;
        for (t = 0; t < Z; t++) {
          int16_t x = v[i][t] - o[t], a = x < 0 ? -x : x;
          v[i][t] = x;
          sign[t] ^= x;
          next[t] = a < least[t] ? least[t] : a < next[t] ? a : next[t];
          least[t] = a < least[t] ? a : least[t];
        }
      }
      for (t = 0; t < Z; t++) { low[t] = (least[t] * 13 + 8) >> 4; high[t] = (next[t] * 13 + 8) >> 4; }
      for (i = 0; i < d; i++) {
        int8_t *o = note + i * Z;
        for (t = 0; t < Z; t++) {
          int16_t x = v[i][t], a = x < 0 ? -x : x, y = a == least[t] ? high[t] : low[t], s = (int16_t)(sign[t] ^ x) >> 15;
          y = (y ^ s) - s;
          o[t] = (int8_t)y;
          x += y;
          v[i][t] = x > 2000 ? 2000 : x < -2000 ? -2000 : x;
        }
      }
      for (i = 0; i < deg; i++) {
        int16_t *g = belief + c->group[from + i] * Z;
        int turn = c->turn[from + i];
        memcpy(g + turn, v[i], (Z - turn) * sizeof *g);
        memcpy(g, v[i] + Z - turn, turn * sizeof *g);
      }
      memcpy(own, v[deg], sizeof v[0]);
      if (r) memcpy(before, v[deg + 1], sizeof v[0]);
      else memcpy(before, v[deg + 1] + 1, sizeof v[0] - sizeof v[0][0]);
      note += d * Z;
    }
    if (unhappy) *unhappy = bad;
    if (!bad) return round;
    /* Getting nowhere? More pictures will help, and more rounds won't. */
    if (round % 8 == 0) { if (bad > before_bad * .93) return -1; before_bad = bad; }
  }
  return -1;
}
