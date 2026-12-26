/* Squeezes a Bible as far as it will go, and opens it again.
 *
 * It guesses every word from the ones before it, a yes or no at a time. Seventeen guessers each look at something
 * different (the last word, the last three, the kinds of words, what this book and chapter have said so far, where
 * in the verse this is), three more look for an earlier passage that ran the same way, and a small network
 * that learns as it goes decides whom to trust. Whoever opens it runs the same guesses in step.
 *
 * All arithmetic is plain + - * / on floats, in a fixed order, so every machine gets the same answers.
 * Compile without -ffast-math, and with -ffp-contract=off. */
#include "press.h"
#include <stdlib.h>
#include <string.h>

typedef uint32_t u32;
typedef uint64_t u64;
enum { CTX = 17, IN = CTX * 2 + 4, KINDS = 256, BITS = 22, RUNS = 3 };

/* ---- Tables for the two curves everything uses ---- */
static float logit_of[4098], squash_of[4097]; /* over 0..1, and over -12..12 */
static double exp_(double x) { double t = 1, s = 1; int i; x /= 4096; for (i = 1; i < 8; i++) { t *= x / i; s += t; } for (i = 0; i < 12; i++) s *= s; return s; }
static double log_(double x) { double y = 0; int i; for (i = 0; i < 40; i++) { double e = exp_(y); y += 2 * (x - e) / (x + e); } return y; }
static void curves(void) {
  int i;
  if (squash_of[4096] > 0) return;
  for (i = 0; i <= 4096; i++) {
    double p = i ? i < 4096 ? i / 4096. : 1 - 1 / 16384. : 1 / 16384.;
    logit_of[i] = (float)log_(p / (1 - p));
    squash_of[i] = (float)(1 / (1 + exp_(-(i - 2048) * 12. / 2048)));
  }
  logit_of[4097] = logit_of[4096];
}
/* p is from 0 to 1 */
static inline float logit(float p) { float x = p * 4096; int i = (int)x; float f = x - i; return logit_of[i] * (1 - f) + logit_of[i + 1] * f; }
static inline float squash(float x) {
  int i; float f;
  if (x > 11.9f) x = 11.9f;
  if (x < -11.9f) x = -11.9f;
  x = (x + 12) * (2048 / 12.f); i = (int)x; f = x - i;
  return squash_of[i] * (1 - f) + squash_of[i + 1] * f;
}

/* ---- The arithmetic coder ---- */
typedef struct { uint8_t *out; const uint8_t *in, *end; size_t n; u32 lo, hi, x; int writing; } coder;
static int code_bit(coder *c, int bit, float one) { /* `one` is the chance of a 1 */
  u32 p = (u32)(one * 65536), mid;
  p = p < 1 ? 1 : p > 65535 ? 65535 : p;
  mid = c->lo + (u32)(((u64)(c->hi - c->lo) * p) >> 16);
  if (!c->writing) bit = c->x <= mid;
  if (bit) c->hi = mid; else c->lo = mid + 1;
  while (!((c->lo ^ c->hi) >> 24)) {
    if (c->writing) c->out[c->n++] = c->hi >> 24;
    else c->x = c->x << 8 | (c->in < c->end ? *c->in++ : 0);
    c->lo <<= 8; c->hi = c->hi << 8 | 255;
  }
  return bit;
}
static void coder_done(coder *c) { int i; for (i = 0; i < 4; i++) { c->out[c->n++] = c->lo >> 24; c->lo = c->lo << 8 | 255; } }
static void coder_open(coder *c, const uint8_t *in, size_t n) { int i; memset(c, 0, sizeof *c); c->hi = ~0u; c->in = in; c->end = in + n; for (i = 0; i < 4; i++) c->x = c->x << 8 | (c->in < c->end ? *c->in++ : 0); }

static inline u32 hash(u32 a, u32 b) {
  u64 z = ((u64)a * 0x9E3779B97F4A7C15ull) ^ ((u64)b * 0xD6E8FEB86659FD93ull);
  z ^= z >> 29; z *= 0xBF58476D1CE4E5B9ull;
  return (u32)(z >> 32);
}

/* ---- The word list: written letter by letter, in order of kind ---- */
enum { SEES = 10 };
typedef struct { struct { uint16_t p; uint16_t n; } c[SEES][1 << 16]; float w[256][SEES * 2]; } letters;
static int letter_bit(coder *c, letters *l, const u32 *ctx, int set, u32 node, int bit) {
  float x[SEES * 2], dot = 0, p, err, *w = l->w[set]; int i, at[SEES];
  for (i = 0; i < SEES; i++) {
    float q; at[i] = hash(ctx[i], node) >> 16;
    q = (l->c[i][at[i]].p + .5f) / 65536;
    x[i * 2] = l->c[i][at[i]].n ? logit(q) : 0;
    x[i * 2 + 1] = l->c[i][at[i]].n > 2 ? x[i * 2] : 0; /* seen a few times: worth more */
    dot += x[i * 2] * w[i * 2] + x[i * 2 + 1] * w[i * 2 + 1];
  }
  p = squash(dot);
  if (p < .0002f) p = .0002f;
  if (p > .9998f) p = .9998f;
  bit = code_bit(c, bit, p);
  err = (bit - p) * .02f;
  for (i = 0; i < SEES; i++) {
    int n = l->c[i][at[i]].n; float to = l->c[i][at[i]].p;
    w[i * 2] += err * x[i * 2]; w[i * 2 + 1] += err * x[i * 2 + 1];
    to += ((bit ? 65535 : 0) - to) / (n + 1.5f);
    l->c[i][at[i]].p = (uint16_t)(to < 32 ? 32 : to > 65503 ? 65503 : to);
    if (n < (i < 2 ? 250 : 60)) l->c[i][at[i]].n++;
  }
  return bit;
}
/* `line` is the word so far, n letters; `above` is the word before it in the list. */
static int letter(coder *c, letters *l, int kind, const char *line, int n, const char *above, int alike, int ch) {
  u32 ctx[SEES], node = 1, c1 = n ? (uint8_t)line[n - 1] : 0, c2 = n > 1 ? (uint8_t)line[n - 2] : 0, c3 = n > 2 ? (uint8_t)line[n - 3] : 0, c4 = n > 3 ? (uint8_t)line[n - 4] : 0, whole = 0;
  u32 up = alike ? (uint8_t)above[n] + 1 : 0;
  int i;
  for (i = 0; i < n; i++) whole = hash(whole, (uint8_t)line[i] + 1);
  ctx[0] = 0; ctx[1] = c1 + 1; ctx[2] = c1 | c2 << 8; ctx[3] = c1 | c2 << 8 | c3 << 16; ctx[4] = c1 | c2 << 8 | c3 << 16 | c4 << 24;
  ctx[5] = hash(kind, c1); ctx[6] = hash(kind + 300, c1 | c2 << 8); ctx[7] = hash(up, n < 3 ? n : 3); ctx[8] = whole; ctx[9] = hash(n < 12 ? n : 12, c1);
  for (i = 7; i >= 0; i--) node = node * 2 + letter_bit(c, l, ctx, (n < 7 ? n : 7) * 2 + (alike && n ? 1 : 0), node, ch >> i & 1);
  return node & 255;
}

/* ---- The guesser ---- */
typedef struct { uint16_t p; uint8_t n, check; } cell;
enum { BANDS = 10, MARKS = 33 };
typedef struct {
  int words;
  char **word;
  uint8_t *kind, *sort;      /* what kind of word, and whether it is a word at all */
  u32 *path_at; u32 *path;   /* the yes and no answers that lead to a word: node * 2 + answer */
  int nodes;
  int32_t *branch;           /* node * 2 + answer -> the next node, or -1 - word */
  int root;
  cell *cells;
  float (*trust)[BANDS][MARKS];
  float *w1, *w2, *w3, *w4, last[64][4], (*fix1)[MARKS], (*fix2)[MARKS], rate[256], agree[RUNS][64];
  u32 *past; u32 count;
  u32 *seen[RUNS], follow[RUNS]; int run[RUNS];
  /* where we are */
  u32 near[4], kept[4]; int chapter, book, section, genre, since, heading, quote, red, note;
  int v_verse, v_end, v_note, v_note_end, v_red, v_red_end;
} guesser;

static const uint8_t CHAPTERS[66] = {50,40,27,36,34,24,21,4,31,24,22,25,29,36,10,13,10,42,150,31,12,8,66,52,5,48,12,14,3,9,1,4,7,3,3,3,2,14,4,28,16,24,21,28,16,16,13,6,6,4,4,5,3,6,4,3,1,13,5,5,3,5,1,1,1,22};
enum { WORD = 1, NUMBER = 2, PARA = 4, HEAD = 8, OPENS = 16, SHUTS = 32 };

static int find(guesser *g, const char *s) { int i; for (i = 0; i < g->words; i++) if (!strcmp(g->word[i], s)) return i; return -1; }

enum { DEEP = 200 };
/* The tree of kinds, written from the top down: 1 means it splits. */
static int32_t grow(guesser *g, const uint8_t **shape, int *left, const int *leaf, int *kind, int *node, int depth) {
  int32_t self, i;
  if (--*left < 0 || depth > 100) { *left = -1; return 0; }
  if (!*(*shape)++) return *kind < KINDS ? leaf[(*kind)++] : 0;
  self = (*node)++;
  for (i = 0; i < 2; i++) g->branch[self * 2 + i] = grow(g, shape, left, leaf, kind, node, depth + 1);
  return self;
}
/* Notes the path to every word. */
static int trace(guesser *g, int32_t at, u32 *trail, int depth, size_t *used, size_t *room) {
  u32 i;
  if (at < 0) {
    if (*used + depth > *room) g->path = realloc(g->path, (*room = *room * 2 + 65536) * 4);
    memcpy(g->path + *used, trail, depth * 4);
    g->path_at[(-1 - at) * 2] = (u32)*used; g->path_at[(-1 - at) * 2 + 1] = depth;
    *used += depth;
    return 1;
  }
  if (depth == DEEP) return 0;
  for (i = 0; i < 2; i++) { trail[depth] = (u32)at * 2 + i; if (!trace(g, g->branch[at * 2 + i], trail, depth + 1, used, room)) return 0; }
  return 1;
}

/* Builds the tree of answers. `shape` is the tree of kinds; within a kind, common words come first in the list,
 * and a word's place in it gives how often to expect it. */
static int build(guesser *g, const uint8_t *shape, const int *size) {
  int nodes, kind, first = 0;
  int leaf_root[KINDS];
  g->branch = malloc((size_t)(g->words + KINDS) * 2 * sizeof *g->branch);
  /* Inside each kind: a Huffman tree over 1 / (place + 2). */
  { int64_t *weight = malloc((size_t)(g->words * 2 + 2) * sizeof *weight); int32_t *ref = malloc((size_t)(g->words * 2 + 2) * sizeof *ref);
    nodes = KINDS;
    for (kind = 0; kind < KINDS; kind++) {
      int n = size[kind], leaf = n - 1, made = 0, made_n = 0, k; /* two queues: leaves from rare to common, then made nodes */
      if (n == 0) return 0;
      for (k = 0; k < n; k++) { weight[k] = 100000000 / (k + 2); ref[k] = -1 - (first + k); }
      if (n == 1) { leaf_root[kind] = ref[0]; first++; continue; }
      { int64_t *mw = weight + n; int32_t *mr = ref + n;
        while (leaf + 1 + (made_n - made) > 1) {
          int64_t w = 0; int s;
          for (s = 0; s < 2; s++) {
            int32_t r;
            if (leaf >= 0 && (made >= made_n || weight[leaf] <= mw[made])) { w += weight[leaf]; r = ref[leaf--]; } else { w += mw[made]; r = mr[made++]; }
            g->branch[nodes * 2 + s] = r;
          }
          mw[made_n] = w; mr[made_n++] = nodes++;
        }
        leaf_root[kind] = mr[made_n - 1]; }
      first += n;
    }
    free(weight); free(ref); }
  { const uint8_t *next = shape; int left = 2 * KINDS - 1, kind_at = 0, node_at = 0;
    g->root = grow(g, &next, &left, leaf_root, &kind_at, &node_at, 0);
    if (left || kind_at != KINDS) return 0; }
  g->nodes = nodes;
  g->path_at = calloc((size_t)g->words + 1, 8);
  { u32 trail[DEEP]; size_t used = 0, room = 0; return trace(g, g->root, trail, 0, &used, &room); }
}

static void ready(guesser *g) {
  int i, j, k;
  g->sort = calloc(g->words, 1);
  for (i = 0; i < g->words; i++) {
    const unsigned char *s = (const unsigned char *)g->word[i]; int t = 0;
    if (*s == '\\') { t = PARA; if (!strcmp((const char *)s, "\\s1") || !strcmp((const char *)s, "\\s2")) t |= HEAD | 64; if (!strcmp((const char *)s, "\\r") || !strcmp((const char *)s, "\\ms")) t |= HEAD; }
    else if (*s >= '0' && *s <= '9') t = NUMBER;
    else if (((*s | 32) >= 'a' && (*s | 32) <= 'z') || *s == 0xC3) t = strcmp((const char *)s, "V") && strcmp((const char *)s, "SKIP") ? WORD : 0;
    else { if (strstr((const char *)s, "\xE2\x80\x9C")) t |= OPENS; if (strstr((const char *)s, "\xE2\x80\x9D")) t |= SHUTS; }
    g->sort[i] = t;
  }
  g->v_verse = find(g, "V"); g->v_end = find(g, "\\end"); g->v_note = find(g, "\1"); g->v_note_end = find(g, "\2"); g->v_red = find(g, "\3"); g->v_red_end = find(g, "\4");
  { static cell table[1 << BITS]; g->cells = table; }
  for (i = 0; i < 1 << BITS; i++) { g->cells[i].p = 32768; g->cells[i].n = g->cells[i].check = 0; }
  g->trust = malloc(sizeof *g->trust * CTX); g->fix1 = malloc(sizeof *g->fix1 * 1024); g->fix2 = malloc(sizeof *g->fix2 * 65536);
  for (k = 0; k < MARKS; k++) {
    float s = squash((k - 16) / 2.f);
    for (i = 0; i < CTX; i++) for (j = 0; j < BANDS; j++) g->trust[i][j][k] = s;
    for (i = 0; i < 1024; i++) g->fix1[i][k] = s;
    for (i = 0; i < 65536; i++) g->fix2[i][k] = s;
  }
#define WEIGHTS(name, count) name = malloc((size_t)(count) * IN * 4); for (i = 0; i < (count) * IN; i++) name[i] = .18f
  WEIGHTS(g->w1, 1024); WEIGHTS(g->w2, g->nodes + 4); WEIGHTS(g->w3, 512); WEIGHTS(g->w4, KINDS + 1);
  for (i = 0; i < 64; i++) for (j = 0; j < 4; j++) g->last[i][j] = .25f;
  for (i = 0; i < 256; i++) g->rate[i] = 1 / (i + 1.6f);
  for (i = 0; i < RUNS; i++) { g->seen[i] = calloc(1 << 20, 4); for (j = 0; j < 64; j++) g->agree[i][j] = .7f; }
}
static void finish(guesser *g) {
  int i;
  if (g->word) for (i = 0; i < g->words; i++) free(g->word[i]);
  free(g->word); free(g->kind); free(g->sort); free(g->path_at); free(g->path); free(g->branch); free(g->trust); free(g->w1); free(g->w2); free(g->w3); free(g->w4);
  free(g->fix1); free(g->fix2); free(g->past);
  for (i = 0; i < RUNS; i++) free(g->seen[i]);
}

static int guess(guesser *g, coder *c, const u32 *ctx, u32 node, int depth, int mode, int bit, int around) {
  float x[IN], out[4], prob[4], *ws[4], *last = g->last[mode * 32 + (depth < 31 ? depth : 31)], sum = 0, p, final, pos, f, r[CTX];
  cell *at[CTX]; int slot[CTX], band[CTX], n = 0, i, k, sure = 0, row = 0, j;
  float share[CTX];
  for (k = 0; k < CTX; k++) {
    u32 h = hash(ctx[k], node), ix = h >> (32 - BITS); uint8_t check = h & 255; cell *t = &g->cells[ix], *t2 = &g->cells[ix ^ 1]; float s;
    check += !check;
    if (t->check != check) { if (t2->check == check) t = t2; else { if (t2->n < t->n) t = t2; t->p = 32768; t->n = 0; t->check = check; } }
    at[k] = t;
    band[k] = t->n < 6 ? t->n : t->n < 12 ? 6 : t->n < 25 ? 7 : t->n < 60 ? 8 : 9;
    s = logit((t->p + .5f) / 65536);
    if (s > 7.99f) s = 7.99f;
    if (s < -7.99f) s = -7.99f;
    s = (s + 8) * 2; slot[k] = (int)s; share[k] = s - slot[k];
    { const float *q = g->trust[k][band[k]] + slot[k]; r[k] = q[0] * (1 - share[k]) + q[1] * share[k]; }
    if (t->n) { x[n++] = logit(r[k]); x[n++] = (r[k] - .5f) * 2.5f; } else { x[n++] = 0; x[n++] = 0; }
  }
  for (i = 0; i < RUNS; i++) {
    float in = 0;
    if (!mode && g->run[i]) {
      u32 w = g->past[g->follow[i]];
      const u32 *path = g->path + g->path_at[w * 2];
      if (depth < (int)g->path_at[w * 2 + 1] && path[depth] >> 1 == node) {
        int len = (g->run[i] < 15 ? g->run[i] : 15) * 2 + (depth > 2);
        in = logit(g->agree[i][len]);
        if (!(path[depth] & 1)) in = -in;
        if (!row) row = i == 0 ? 1 + (g->run[0] / 4 < 6 ? g->run[0] / 4 : 6) : 8 + (g->run[i] - 1 < 7 ? g->run[i] - 1 : 7);
      }
    }
    x[n++] = in;
  }
  x[n++] = .3f;
  sure = ((at[2]->n > 0) + (at[3]->n > 0) + (at[5]->n > 0) + (at[8]->n > 0)) * 4 + (at[7]->n > 3) * 2 + (at[4]->n > 0);
  row = row * 32 + sure;
  ws[0] = g->w1 + row * IN; ws[1] = g->w2 + (size_t)node * IN; ws[2] = g->w3 + ((depth < 15 ? depth : 15) * 16 + (around & 15)) * IN; ws[3] = g->w4 + (around >> 4) * IN;
  for (i = 0; i < 4; i++) {
    float d0 = 0, d1 = 0, d2 = 0, d3 = 0, d; const float *w = ws[i];
    for (k = 0; k + 3 < IN; k += 4) { d0 += w[k] * x[k]; d1 += w[k + 1] * x[k + 1]; d2 += w[k + 2] * x[k + 2]; d3 += w[k + 3] * x[k + 3]; }
    d = (d0 + d1) + (d2 + d3);
    for (; k < IN; k++) d += w[k] * x[k];
    if (d > 11) d = 11;
    if (d < -11) d = -11;
    out[i] = d; prob[i] = squash(d);
    sum += last[i] * d;
  }
  p = squash(sum);
  if (sum > 7.99f) sum = 7.99f;
  if (sum < -7.99f) sum = -7.99f;
  pos = (sum + 8) * 2; j = (int)pos; f = pos - j;
  { float *a = g->fix1[row], *b = g->fix2[hash(node, ctx[1]) >> 16];
    float p1 = a[j] * (1 - f) + a[j + 1] * f, p2 = b[j] * (1 - f) + b[j + 1] * f;
    final = squash(.4f * sum + .3f * logit(p1) + .3f * logit(p2));
    if (final > .99998f) final = .99998f;
    if (final < .00002f) final = .00002f;
    bit = code_bit(c, bit, final);
    a[j] += (bit - a[j]) * .02f * (1 - f); a[j + 1] += (bit - a[j + 1]) * .02f * f;
    b[j] += (bit - b[j]) * .02f * (1 - f); b[j + 1] += (bit - b[j + 1]) * .02f * f; }
  for (i = 0; i < 4; i++) {
    float e = (bit - prob[i]) * .01f, *w = ws[i];
    last[i] += .0005f * (bit - p) * out[i];
    for (k = 0; k < IN; k++) w[k] += e * x[k];
  }
  for (i = 0; i < RUNS; i++) if (x[CTX * 2 + i] != 0) {
    int len = (g->run[i] < 15 ? g->run[i] : 15) * 2 + (depth > 2), said = x[CTX * 2 + i] > 0; float *a = &g->agree[i][len];
    if (*a < .5f) said = !said;
    *a += ((said == bit) - *a) * .004f;
    if (*a > .9995f) *a = .9995f;
    if (*a < .501f) *a = .501f;
  }
  for (k = 0; k < CTX; k++) {
    cell *t = at[k]; int go = bit ? 65535 : 0; float to;
    if (t->n) { float *q = g->trust[k][band[k]] + slot[k]; q[0] += (bit - q[0]) * .008f * (1 - share[k]); q[1] += (bit - q[1]) * .008f * share[k]; }
    to = t->p + (go - t->p) * g->rate[t->n];
    t->p = (uint16_t)(to < 16 ? 16 : to > 65519 ? 65519 : to);
    if (t->n < 90) t->n++;
  }
  return bit;
}

/* One word, and whether it has capitals: 0 none, 1 the first, 2 all. Writes it, or reads it if `c` is reading. */
static u32 token(guesser *g, coder *c, u32 t) {
  static const int LONG[RUNS] = {6, 3, 1};
  u32 w1, w2, w3, k1, k2, k3, ctx[CTX], w; int i, n = 0, caps = t & 3, depth, around;
#define BACK(i) (g->count >= (u32)(i) ? g->past[g->count - (i)] + 1 : 0)
#define KIND(w) ((w) ? g->kind[(w) - 1] + 1 : 0)
  w1 = BACK(1); w2 = BACK(2); w3 = BACK(3); k1 = KIND(w1); k2 = KIND(w2); k3 = KIND(w3);
  ctx[n++] = 0;
  ctx[n++] = w1;
  ctx[n++] = hash(w1, w2);
  ctx[n++] = hash(hash(w1, w2), w3);
  ctx[n++] = hash(g->section, 77);
  ctx[n++] = hash(g->near[0], g->near[1]);
  ctx[n++] = hash(k1, k2);
  ctx[n++] = hash(hash(k1, k2), k3);
  ctx[n++] = hash(w1, hash(k2, k3));
  ctx[n++] = hash(k1, w2);
  ctx[n++] = hash(g->near[1], k1);
  ctx[n++] = hash(hash(g->heading, g->since < 30 ? g->since : 30), k1);
  ctx[n++] = hash(g->book, 7);
  ctx[n++] = hash(g->chapter, 9);
  ctx[n++] = hash(hash(g->quote, g->red), hash(g->note, w1));
  ctx[n++] = hash(g->book, w1);
  ctx[n++] = hash(g->genre, k1 + 5000);
  for (i = 0; i < CTX; i++) ctx[i] = hash(ctx[i], i + 1);
  { int s = w1 ? g->sort[w1 - 1] : 0; around = (g->note ? 1 : 0) + (s & PARA ? 2 : 0) + (s & WORD ? 4 : 0) + (g->red ? 8 : 0) + ((int)k1 << 4); }
  if (c->writing) {
    const u32 *path = g->path + g->path_at[(t >> 2) * 2]; int len = g->path_at[(t >> 2) * 2 + 1];
    w = t >> 2;
    for (depth = 0; depth < len; depth++) guess(g, c, ctx, path[depth] >> 1, depth, 0, path[depth] & 1, around);
  } else {
    int32_t node = g->root;
    for (depth = 0; node >= 0; depth++) node = g->branch[node * 2 + guess(g, c, ctx, node, depth, 0, 0, around)];
    w = -1 - node; caps = 0;
  }
  if (g->sort[w] & WORD) {
    u32 own[CTX];
    for (i = 0; i < CTX; i++) own[i] = hash(i % 2 ? w + 1 : 0, ctx[i]);
    own[0] = hash(w, 1); own[3] = hash(w1, 1); own[4] = hash(w1, hash(w2, 2));
    if (guess(g, c, own, g->nodes, 0, 1, caps != 0, around)) caps = 1 + guess(g, c, own, g->nodes + 1, 1, 1, caps == 2, around);
    else caps = 0;
  }
  /* Remember it. */
  for (i = 0; i < RUNS; i++) if (g->run[i]) {
    if (g->past[g->follow[i]] == w) { if (g->run[i] < 60) g->run[i]++; g->follow[i]++; } else g->run[i] = 0;
  }
  g->past[g->count++] = w;
  for (i = 0; i < RUNS; i++) {
    u32 h = 0, m; int k;
    for (k = 1; k <= LONG[i]; k++) h = hash(h, BACK(k));
    h >>= 12;
    m = g->seen[i][h];
    if (!g->run[i] && m) { /* the last time these words came, what came next? */
      int len = 0;
      while (len < 40 && (u32)len < m && g->past[m - 1 - len] == g->past[g->count - 1 - len]) len++;
      g->run[i] = len; g->follow[i] = m;
    }
    g->seen[i][h] = g->count;
  }
  { int s = g->sort[w], id = (int)w;
    if (s & (WORD | NUMBER)) { g->near[3] = g->near[2]; g->near[2] = g->near[1]; g->near[1] = g->near[0]; g->near[0] = w + 1; }
    g->since++;
    if (s & 64 || id == g->v_end) g->section++;
    if (s & PARA) { g->since = 0; g->heading = s & HEAD ? id + 1 : 0; }
    if (id == g->v_verse) g->since = 0;
    if (id == g->v_note) { g->note = 1; memcpy(g->kept, g->near, sizeof g->kept); }
    if (id == g->v_note_end) { g->note = 0; memcpy(g->near, g->kept, sizeof g->kept); }
    if (id == g->v_red) g->red = 1;
    if (id == g->v_red_end) g->red = 0;
    if (s & OPENS) g->quote = 1;
    if (s & SHUTS) g->quote = 0;
    if (id == g->v_end) {
      int a = 0, b = 0;
      g->chapter++;
      while (b < 66 && a + CHAPTERS[b] <= g->chapter) a += CHAPTERS[b++];
      g->book = b;
      g->genre = b < 5 ? 0 : b < 17 ? 1 : b < 22 ? 2 : b < 27 ? 3 : b < 39 ? 4 : b < 44 ? 5 : 6;
    } }
  return w << 2 | caps;
}

/* The front of the file: how many, the tree of kinds, how many words of each kind, and the words. */
static void number(coder *c, u32 *v, int bits) { u32 r = 0; int i; for (i = bits - 1; i >= 0; i--) r = r * 2 + code_bit(c, *v >> i & 1, .5f); *v = r; }
static int front(guesser *g, coder *c, u32 *tokens, uint8_t *shape, int *size) {
  letters *l = malloc(sizeof *l); int i, k, w = 0; u32 v;
  char line[256], above[256] = "";
  for (i = 0; i < SEES; i++) for (k = 0; k < 1 << 16; k++) { l->c[i][k].p = 32768; l->c[i][k].n = 0; }
  for (i = 0; i < 256; i++) for (k = 0; k < SEES * 2; k++) l->w[i][k] = .15f;
  v = g->words; number(c, &v, 20); g->words = v;
  number(c, tokens, 24);
  for (i = 0; i < 2 * KINDS - 1; i++) shape[i] = code_bit(c, shape[i], .5f);
  for (i = 0; i < KINDS; i++) { v = size[i]; number(c, &v, 12); size[i] = v; }
  if (!c->writing) {
    int total = 0, splits = 0; for (i = 0; i < KINDS; i++) total += size[i];
    for (i = 0; i < 2 * KINDS - 1; i++) splits += shape[i];
    if (total != g->words || splits != KINDS - 1) { free(l); return 0; }
    g->word = calloc(g->words, sizeof *g->word); g->kind = malloc(g->words);
  }
  for (k = 0; k < KINDS; k++) for (i = 0; i < size[k]; i++, w++) {
    int n = 0, ch, alike = i > 0;
    const char *s = c->writing ? g->word[w] : 0;
    do {
      ch = letter(c, l, k, line, n, above, alike, s ? (unsigned char)s[n] : 0);
      if (alike && (uint8_t)above[n] != ch) alike = 0;
      if (n == 255) { free(l); return 0; }
      line[n++] = (char)ch;
    } while (ch);
    memcpy(above, line, n);
    if (!c->writing) { g->word[w] = malloc(n); memcpy(g->word[w], line, n); }
    g->kind[w] = k;
  }
  free(l);
  return 1;
}

size_t press(const char **words, int count, const int *size, const uint8_t *shape, const uint32_t *tokens, uint32_t n, uint8_t *out) {
  guesser *g = calloc(1, sizeof *g); coder c; uint8_t s[2 * KINDS]; int z[KINDS], i; u32 k;
  curves();
  memset(&c, 0, sizeof c); c.hi = ~0u; c.out = out; c.writing = 1;
  out[c.n++] = 'P'; out[c.n++] = 'W'; out[c.n++] = PRESS_VERSION;
  g->words = count; g->word = malloc(count * sizeof *g->word); g->kind = malloc(count);
  for (i = 0; i < count; i++) { g->word[i] = malloc(strlen(words[i]) + 1); strcpy(g->word[i], words[i]); }
  memcpy(s, shape, 2 * KINDS - 1); memcpy(z, size, sizeof z);
  front(g, &c, &n, s, z);
  press_front = c.n;
  if (!build(g, s, z)) return 0;
  ready(g);
  g->past = malloc((size_t)(n + 1) * 4);
  for (k = 0; k < n; k++) token(g, &c, tokens[k]);
  coder_done(&c);
  finish(g); free(g);
  return c.n;
}
size_t press_front;

int unpress(const uint8_t *in, size_t len, void (*say)(void *me, const char *word, int caps, int is_word), void (*tell)(uint32_t done, uint32_t all), void *me) {
  guesser *g = calloc(1, sizeof *g); coder c; uint8_t s[2 * KINDS] = {0}; int z[KINDS] = {0}; u32 k, n = 0;
  if (len < 8 || in[0] != 'P' || in[1] != 'W' || in[2] != PRESS_VERSION) { free(g); return 0; }
  curves();
  coder_open(&c, in + 3, len - 3);
  if (!front(g, &c, &n, s, z) || !build(g, s, z)) { finish(g); free(g); return 0; }
  ready(g);
  g->past = malloc((size_t)(n + 1) * 4);
  for (k = 0; k < n; k++) {
    u32 t = token(g, &c, 0);
    say(me, g->word[t >> 2], t & 3, g->sort[t >> 2] & (WORD | NUMBER));
    if (tell && k % 8192 == 0) tell(k, n);
  }
  finish(g); free(g);
  return 1;
}
