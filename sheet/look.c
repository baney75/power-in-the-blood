/* Reads a picture of part of a page: finds the marks, works out where on the page they are,
 * then learns how the lens and the ink blurred each tile and undoes it. */
#include "sheet.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct { float x, y, score, cell; int row, col, on; } mark;
enum { MANY = 6000, SPAN = 128, TAPS = 7, FEAT = TAPS * TAPS + 1 };

static const uint8_t *pic;
static int W, H, STRIDE;
static uint32_t *sum; /* running totals, (W + 1) * (H + 1) */
static size_t room;
static float *soft;   /* the picture, smoothed a little */
static size_t soft_room;
static mark found[MANY];
static int marks;
static hint *hints;
static int hint_count, hint_room;
static uint8_t tiles[SPAN * SPAN];
static float enough = 14; /* how much lighter the ring must be than the middle */
static format known; /* the last page seen, for a picture too small to say */

static inline float box(float x, float y, float half) {
  int x0 = (int)(x - half + .5f), y0 = (int)(y - half + .5f), x1 = (int)(x + half + 1.5f), y1 = (int)(y + half + 1.5f);
  if (x0 < 0) x0 = 0;
  if (y0 < 0) y0 = 0;
  if (x1 > W) x1 = W;
  if (y1 > H) y1 = H;
  if (x1 <= x0 || y1 <= y0) return 0;
  return (float)(uint32_t)(sum[(size_t)y1 * (W + 1) + x1] - sum[(size_t)y0 * (W + 1) + x1] - sum[(size_t)y1 * (W + 1) + x0] + sum[(size_t)y0 * (W + 1) + x0])
    / (float)((x1 - x0) * (y1 - y0));
}

/* How much (x, y) looks like a mark: dark in the middle, light all the way round. */
static float score_at(float x, float y, float s) {
  static const float RX[12] = {1, 0, -1, 0, .866f, .5f, -.5f, -.866f, -.866f, -.5f, .5f, .866f};
  static const float RY[12] = {0, 1, 0, -1, .5f, .866f, .866f, .5f, -.5f, -.866f, -.866f, -.5f};
  float dark = box(x, y, 1.6f * s), light = 255;
  int i;
  for (i = 0; i < 12; i++) {
    float v = box(x + RX[i] * 3.6f * s, y + RY[i] * 3.6f * s, .5f * s);
    if (v < light) light = v;
    if (light - dark < enough) return 0;
  }
  return light - dark;
}

static void add_mark(mark m) {
  int i;
  for (i = marks - 1; i >= 0; i--) {
    float dx = found[i].x - m.x, dy = found[i].y - m.y;
    if (dx * dx + dy * dy < 25 * m.cell * m.cell) { if (found[i].score < m.score) found[i] = m; return; }
    if (found[i].y < m.y - 40 * m.cell && i < marks - 400) break;
  }
  if (marks < MANY) found[marks++] = m;
}
static void search(int x0, int y0, int x1, int y1, float s) {
  int step = s < 2.5f ? 1 : (int)(s / 1.6f), x, y, edge = (int)(5 * s) + 1;
  if (x0 < edge) x0 = edge;
  if (y0 < edge) y0 = edge;
  if (x1 > W - edge) x1 = W - edge;
  if (y1 > H - edge) y1 = H - edge;
  for (y = y0; y < y1; y += step)
    for (x = x0; x < x1; x += step) {
      float dark = box(x, y, s), v;
      if (box(x + 3.6f * s, y, .5f * s) - dark < enough || box(x - 3.6f * s, y, .5f * s) - dark < enough || box(x, y + 3.6f * s, .5f * s) - dark < enough) continue;
      v = score_at(x, y, s);
      if (v > 0) { mark m = {x, y, v, s, 0, 0, 0}; add_mark(m); }
    }
}
/* The middle of a mark, to a small part of a pixel: the balance point of its darkness. */
static void centre(mark *m) {
  int turn;
  for (turn = 0; turn < 4; turn++) {
    float r = 3.7f * m->cell, paper = 0, sx = 0, sy = 0, s = 0;
    int i, x, y;
    for (i = 0; i < 12; i++) paper += box(m->x + cosf(i * .5236f) * 3.7f * m->cell, m->y + sinf(i * .5236f) * 3.7f * m->cell, .5f * m->cell);
    paper = paper / 12;
    for (y = (int)(m->y - r); y <= m->y + r + 1; y++)
      for (x = (int)(m->x - r); x <= m->x + r + 1; x++) {
        float d, dx = x - m->x, dy = y - m->y, edge = r + .5f - sqrtf(dx * dx + dy * dy);
        if (x < 0 || y < 0 || x >= W || y >= H || edge <= 0) continue;
        d = paper - pic[(size_t)y * STRIDE + x];
        if (edge < 1) d *= edge;
        s += d; sx += d * dx; sy += d * dy;
      }
    if (s <= 0) return;
    sx /= s; sy /= s;
    m->x += sx; m->y += sy;
    if (sx * sx + sy * sy < 1e-5f) return;
  }
}

/* ---- The marks sit on a grid. Walk it. ---- */
static int16_t *bins; static int bw, bh; static float bs; static int16_t chain[MANY];
static void make_bins(float size) {
  int i;
  bs = size; bw = (int)(W / size) + 1; bh = (int)(H / size) + 1;
  bins = realloc(bins, (size_t)bw * bh * sizeof *bins);
  memset(bins, -1, (size_t)bw * bh * sizeof *bins);
  for (i = 0; i < marks; i++) { int b = (int)(found[i].y / size) * bw + (int)(found[i].x / size); chain[i] = bins[b]; bins[b] = i; }
}
static int nearest(float x, float y, float within) {
  int bx = (int)(x / bs), by = (int)(y / bs), i, j, k, best = -1;
  float d = within * within;
  if (x < 0 || y < 0) return -1;
  for (j = by - 1; j <= by + 1; j++) for (i = bx - 1; i <= bx + 1; i++) {
    if (i < 0 || j < 0 || i >= bw || j >= bh) continue;
    for (k = bins[j * bw + i]; k >= 0; k = chain[k]) {
      float dx = found[k].x - x, dy = found[k].y - y, q = dx * dx + dy * dy;
      if (q < d) { d = q; best = k; }
    }
  }
  return best;
}
static int walk(int seed, float ux, float uy, int id) {
  static int queue[MANY]; static float vec[MANY][4];
  int head = 0, tail = 0, k, d;
  static const int DC[4] = {1, 0, -1, 0}, DR[4] = {0, 1, 0, -1};
  queue[tail++] = seed;
  found[seed].on = id; found[seed].row = found[seed].col = 0;
  vec[seed][0] = ux; vec[seed][1] = uy; vec[seed][2] = -uy; vec[seed][3] = ux;
  while (head < tail) {
    k = queue[head++];
    for (d = 0; d < 4; d++) {
      float vx = DC[d] * vec[k][0] + DR[d] * vec[k][2], vy = DC[d] * vec[k][1] + DR[d] * vec[k][3], len = sqrtf(vx * vx + vy * vy), nx, ny;
      int to = nearest(found[k].x + vx, found[k].y + vy, len * (k == seed ? .15f : .07f));
      if (to < 0 || found[to].on == id) continue;
      nx = found[to].x - found[k].x; ny = found[to].y - found[k].y;
      if (d >= 2) { nx = -nx; ny = -ny; }
      memcpy(vec[to], vec[k], sizeof vec[k]);
      /* The step just taken corrects this axis here; the first steps correct the seed as well. */
      if (d % 2 == 0) { vec[to][0] = nx; vec[to][1] = ny; if (k == seed) { vec[k][0] = nx; vec[k][1] = ny; } }
      else { vec[to][2] = nx; vec[to][3] = ny; if (k == seed) { vec[k][2] = nx; vec[k][3] = ny; } }
      found[to].on = id; found[to].row = found[k].row + DR[d]; found[to].col = found[k].col + DC[d];
      queue[tail++] = to;
    }
  }
  return tail;
}

static int16_t at[SPAN + 2][SPAN + 2]; /* the mark at each place, row + 1 and column + 1, or -1 */
#define AT(r, c) at[(r) + 1][(c) + 1]
static int has(int r, int c) { return r >= 0 && c >= 0 && r < SPAN && c < SPAN && AT(r, c) >= 0; }

static inline float pixel(float x, float y) {
  int ix = (int)x, iy = (int)y;
  float fx = x - ix, fy = y - iy;
  const float *p;
  if (x < 0 || y < 0 || ix >= W - 1 || iy >= H - 1) return -1;
  p = soft + (size_t)iy * W + ix;
  return (p[0] * (1 - fx) + p[1] * fx) * (1 - fy) + (p[W] * (1 - fx) + p[W + 1] * fx) * fy;
}

/* The two ways across the grid at mark k, measured from its neighbours. Needs one on each axis. */
static int grid[256][256]; /* the walked grid before it is placed, +128 */
static int axes(int k, float *u, float *v) {
  int r = found[k].row + 128, c = found[k].col + 128, a, b;
  if (r < 1 || c < 1 || r > 254 || c > 254) return 0;
  a = grid[r][c - 1]; b = grid[r][c + 1];
  if (a < 0 && b < 0) return 0;
  { int n = (a >= 0) + (b >= 0); if (a < 0) a = k; if (b < 0) b = k; u[0] = (found[b].x - found[a].x) / n; u[1] = (found[b].y - found[a].y) / n; }
  a = grid[r - 1][c]; b = grid[r + 1][c];
  if (a < 0 && b < 0) return 0;
  { int n = (a >= 0) + (b >= 0); if (a < 0) a = k; if (b < 0) b = k; v[0] = (found[b].x - found[a].x) / n; v[1] = (found[b].y - found[a].y) / n; }
  return 1;
}
/* Reads the 45 cells beside mark k, if the page's right is `turn` quarter turns from the grid's. */
static int tag(int k, int turn, float *out) {
  float u[2], v[2], a[2], b[2], paper = 0, ink;
  int x, y, i;
  if (!axes(k, u, v)) return 0;
  for (i = 0; i < 2; i++) {
    a[i] = (turn == 0 ? u[i] : turn == 1 ? v[i] : turn == 2 ? -u[i] : -v[i]) / PITCH;
    b[i] = (turn == 0 ? v[i] : turn == 1 ? -u[i] : turn == 2 ? -v[i] : u[i]) / PITCH;
  }
  for (i = -3; i <= 3; i += 2) paper += pixel(found[k].x + 3.5f * a[0] + i * b[0], found[k].y + 3.5f * a[1] + i * b[1]);
  paper /= 4;
  ink = pixel(found[k].x, found[k].y);
  if (paper - ink < 8) return 0;
  for (y = 0; y < MARK; y++) for (x = 0; x < TAG_W; x++) {
    float px = found[k].x + (x + 5) * a[0] + (y - 4) * b[0], py = found[k].y + (x + 5) * a[1] + (y - 4) * b[1], p = pixel(px, py);
    /* Take off what leaks in from the cells next door. */
    float q = pixel(px + a[0], py + a[1]), l = pixel(px - a[0], py - a[1]), up = pixel(px - b[0], py - b[1]), dn = pixel(px + b[0], py + b[1]);
    if (p < 0 || q < 0 || l < 0 || up < 0 || dn < 0) return 0;
    p = p * 1.8f - (q + l + up + dn) * .2f;
    out[y * TAG_W + x] = ((paper + ink) / 2 - p) * 2 / (paper - ink);
  }
  return 1;
}
static float agree(const float *t, uint64_t w, int n) {
  float s = 0;
  int i;
  for (i = 0; i < n; i++) s += w >> i & 1 ? t[i] : -t[i];
  return s / n;
}

/* ---- Undoing the blur ---- */
static int solve(float *a, float *b, int n) { /* Cholesky; the answer replaces b */
  int i, j, k;
  for (i = 0; i < n; i++) {
    for (j = 0; j <= i; j++) {
      float s = a[i * n + j];
      for (k = 0; k < j; k++) s -= a[i * n + k] * a[j * n + k];
      if (i == j) { if (s <= 1e-9f) return 0; a[i * n + i] = sqrtf(s); } else a[i * n + j] = s / a[j * n + j];
    }
  }
  for (i = 0; i < n; i++) { float s = b[i]; for (k = 0; k < i; k++) s -= a[i * n + k] * b[k]; b[i] = s / a[i * n + i]; }
  for (i = n - 1; i >= 0; i--) { float s = b[i]; for (k = i + 1; k < n; k++) s -= a[k * n + i] * b[k]; b[i] = s / a[i * n + i]; }
  return 1;
}

static void point(int r, int c, float *p) { /* where mark (r, c) is, or would be */
  if (has(r, c)) { p[0] = found[AT(r, c)].x; p[1] = found[AT(r, c)].y; return; }
  p[0] = 1e9f;
}
static void curve(float t, float *w) { /* Catmull-Rom */
  float t2 = t * t, t3 = t2 * t;
  w[0] = (-t3 + 2 * t2 - t) / 2; w[1] = (3 * t3 - 5 * t2 + 2) / 2; w[2] = (-3 * t3 + 4 * t2 + t) / 2; w[3] = (t3 - t2) / 2;
}

enum { EDGE = 4, SIDE = PITCH + 2 * EDGE + 1, HALF = 2 * SIDE + 2 * (TAPS / 2) };
static float patch[HALF][HALF], flat[HALF][HALF], y_out[SIDE][SIDE];
static float weights[FEAT];
static int warm;

static float tile(const format *f, int r, int c, const int32_t *map) {
  int i, j, x, y, pass, n;
  /* most tiles own PITCH x PITCH cells; those at the rim also own the half marks beyond them */
  int x0 = c ? 0 : -EDGE, y0 = r ? 0 : -EDGE, x1 = c == f->across - 2 ? PITCH + EDGE + 1 : PITCH, y1 = r == f->down - 2 ? PITCH + EDGE + 1 : PITCH;
  float g[4][4][2], mu, var, told = 0, doubt;
  static float A[FEAT * FEAT], B[FEAT], row[FEAT];
  int width = sheet_width(f), cells = 0;
  for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) point(r + i - 1, c + j - 1, g[i][j]);
  /* Missing neighbours: where a flat page, seen at the angle these four corners show, would have them. */
  { float *p = g[1][1], *q = g[1][2], *u = g[2][2], *v = g[2][1];
    float ax = q[0] - u[0], ay = q[1] - u[1], bx = v[0] - u[0], by = v[1] - u[1], sx = p[0] - q[0] + u[0] - v[0], sy = p[1] - q[1] + u[1] - v[1];
    float det = ax * by - bx * ay, m = (sx * by - bx * sy) / det, n2 = (ax * sy - sx * ay) / det;
    for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) if (g[i][j][0] > 1e8f) {
      float X = j - 1.f, Y = i - 1.f, d = 1 + m * X + n2 * Y; int k;
      if (d < .3f) return 0;
      for (k = 0; k < 2; k++) g[i][j][k] = ((q[k] - p[k] + m * q[k]) * X + (v[k] - p[k] + n2 * v[k]) * Y + p[k]) / d;
    } }
  for (y = 0; y < HALF; y++) {
    float wy[4], q[4][2];
    curve(((y - TAPS / 2) * .5f - EDGE) / PITCH, wy);
    for (j = 0; j < 4; j++) for (i = 0; i < 2; i++) q[j][i] = wy[0] * g[0][j][i] + wy[1] * g[1][j][i] + wy[2] * g[2][j][i] + wy[3] * g[3][j][i];
    for (x = 0; x < HALF; x++) {
      static float wx[HALF][4]; static int ready;
      float *w, p;
      if (!ready) { for (i = 0; i < HALF; i++) curve(((i - TAPS / 2) * .5f - EDGE) / PITCH, wx[i]); ready = 1; }
      w = wx[x];
      p = pixel(w[0] * q[0][0] + w[1] * q[1][0] + w[2] * q[2][0] + w[3] * q[3][0], w[0] * q[0][1] + w[1] * q[1][1] + w[2] * q[2][1] + w[3] * q[3][1]);
      patch[y][x] = p < 0 ? 128 : p;
    }
  }
  /* Take away the light: the average of the 17 x 17 cells around each point. */
  { static float run[HALF + 1][HALF + 1]; const int R = 16;
    float sq = 0;
    for (y = 0; y < HALF; y++) for (x = 0; x < HALF; x++) run[y + 1][x + 1] = run[y][x + 1] + run[y + 1][x] - run[y][x] + patch[y][x] - 128;
    for (y = 0; y < HALF; y++) for (x = 0; x < HALF; x++) {
      int a = x > R ? x - R : 0, b = x + R + 1 < HALF ? x + R + 1 : HALF, e = y > R ? y - R : 0, d = y + R + 1 < HALF ? y + R + 1 : HALF;
      float m = (run[d][b] - run[e][b] - run[d][a] + run[e][a]) / ((b - a) * (d - e)), v = m + 128 - patch[y][x];
      flat[y][x] = v; sq += v * v;
    }
    sq = sqrtf(sq / (HALF * HALF));
    if (sq < 2) return 0;
    for (y = 0; y < HALF; y++) for (x = 0; x < HALF; x++) flat[y][x] /= sq;
  }
#define FEATURES(X, Y) { int fy, fx, m = 0; for (fy = 0; fy < TAPS; fy++) for (fx = 0; fx < TAPS; fx++) row[m++] = flat[2 * ((Y) + EDGE) + fy][2 * ((X) + EDGE) + fx]; row[m] = 1; }
  if (!warm) {
    memset(weights, 0, sizeof weights);
    weights[24] = 1.4f; weights[24 - 2] = weights[24 + 2] = weights[24 - 14] = weights[24 + 14] = -.2f;
  }
  for (pass = 0; pass < 3; pass++) {
    n = 0;
    memset(A, 0, sizeof A); memset(B, 0, sizeof B);
    for (y = 0; y < PITCH; y++) for (x = (y + pass) % 2; x < PITCH; x += 2) {
      float want, v = 0;
      int cx = x + EDGE, cy = y + EDGE; /* cell within the block whose corner is the mark's corner */
      FEATURES(x, y)
      if (cy < MARK && cx < MARK) want = cx >= 2 && cx < 7 && cy >= 2 && cy < 7 ? 1 : -1;
      else { for (i = 0; i < FEAT; i++) v += weights[i] * row[i]; want = v > 0 ? 1 : -1; if (fabsf(v) < .15f) continue; }
      for (i = 0; i < FEAT; i++) { float q = row[i]; float *a = A + i * FEAT; for (j = 0; j <= i; j++) a[j] += q * row[j]; B[i] += q * want; }
      n++;
    }
    for (i = 0; i < FEAT; i++) A[i * FEAT + i] += .004f * n;
    if (!solve(A, B, FEAT)) return 0;
    memcpy(weights, B, sizeof weights);
    if (warm && pass == 1) break;
  }
  mu = 0; var = 0;
  for (y = y0; y < y1; y++) for (x = x0; x < x1; x++) {
    float v = 0;
    FEATURES(x, y)
    for (i = 0; i < FEAT; i++) v += weights[i] * row[i];
    y_out[y + EDGE][x + EDGE] = v; mu += fabsf(v); var += v * v; cells++;
  }
  mu /= cells; var /= cells;
  { float all = var, s2; int turn;
    s2 = all - mu * mu * .97f; if (s2 < .001f) s2 = .001f;
    for (turn = 0; turn < 12; turn++) {
      float m = 0;
      for (y = y0; y < y1; y += 1) for (x = x0 + (y & 1); x < x1; x += 2) { float v = y_out[y + EDGE][x + EDGE]; m += v * tanhf(mu * v / s2); }
      mu = m / (cells / 2); s2 = all - mu * mu; if (s2 < .001f) s2 = .001f;
    }
    var = s2; }
  if (mu * mu / var < .08f) { warm = 0; return 0; }
  warm = 1;
  /* The filter was trained on its own guesses, so in a poor picture it thinks too well of itself. */
  { float wrong = 0;
    for (y = y0; y < y1; y++) for (x = x0; x < x1; x++) wrong += 1 / (1 + expf(fabsf(2 * mu * y_out[y + EDGE][x + EDGE] / var)));
    doubt = 1 - 9.5f * wrong / cells; if (doubt < .4f) doubt = .4f; }
  for (y = y0; y < y1; y++) for (x = x0; x < x1; x++) {
    int32_t b = map[(r * PITCH + y + EDGE) * width + c * PITCH + x + EDGE];
    float l;
    if (b < 0) continue;
    l = -2 * mu * y_out[y + EDGE][x + EDGE] / var; /* ink is a 1 */
    /* Now and then ink fills a white dot completely, and no picture can tell. So never be too sure. */
    { float e = expf(-fabsf(l)), sure = logf((1 + .006f) / (e + .006f * (1 + e) * .5f + .003f)); l = l < 0 ? -sure : sure; }
    l *= doubt;
    if (hint_count == hint_room) hints = realloc(hints, (hint_room = hint_room ? hint_room * 2 : 1 << 20) * sizeof *hints);
    hints[hint_count].bit = b; hints[hint_count++].belief = l;
    told += 1 - log2f(1 + expf(-fabsf(l))) - fabsf(l) * 1.442695f / (1 + expf(fabsf(l)));
  }
  return told;
}

static void threshold(float size) {
  float mean = 0, sq = 0; int i;
  for (i = 0; i < 1024; i++) { float v = box(W * .2f + W * .6f * (i % 32) / 32, H * .2f + H * .6f * (i / 32) / 32, .5f * size); mean += v; sq += v * v; }
  mean /= 1024; sq = sqrtf(sq / 1024 - mean * mean);
  enough = sq * 1.15f > 8 ? sq * 1.15f : 8;
}
/* How well the known pattern around a mark, 9 x 14 cells, fits at (x, y): 1 is perfectly. */
static float fits(float x, float y, const float *a, const float *b, uint64_t word, int whole) {
  float sv = 0, svv = 0, st = 0, stt = 0, svt = 0, d;
  int i, j, n = 0;
  for (j = 0; j < MARK; j++) for (i = 0; i < (whole ? MARK + TAG_W : MARK); i++) {
    float v, t;
    if (i < MARK) t = i >= 2 && i < 7 && j >= 2 && j < 7;
    else { int k = j * TAG_W + i - MARK; if (k >= WHERE) continue; t = word >> k & 1; }
    v = pixel(x + (i - 4) * a[0] + (j - 4) * b[0], y + (i - 4) * a[1] + (j - 4) * b[1]);
    if (v < 0) return -1;
    v = 255 - v;
    sv += v; svv += v * v; st += t; stt += t * t; svt += v * t; n++;
  }
  d = (svv - sv * sv / n) * (stt - st * st / n);
  return d > 0 ? (svt - sv * st / n) / sqrtf(d) : 0;
}
/* Slides a mark to where its pattern fits best, and says how well that is. */
static float settle(mark *m, const float *a, const float *b, uint64_t word, int whole) {
  float step = 1, best = fits(m->x, m->y, a, b, word, whole);
  int i, j, go;
  if (whole && best < -.5f) return -1;
  for (go = 0; go < 5; go++) {
    float bx = m->x, by = m->y; int reach = go ? 1 : 2;
    for (j = -reach; j <= reach; j++) for (i = -reach; i <= reach; i++) {
      float x = m->x + (i * a[0] + j * b[0]) * step, y = m->y + (i * a[1] + j * b[1]) * step, f = i || j ? fits(x, y, a, b, word, whole) : best;
      if (f > best) { best = f; bx = x; by = y; }
    }
    m->x = bx; m->y = by;
    step *= .5f;
  }
  return best;
}

/* The middle one of n numbers. */
static int by_size(const void *a, const void *b) { float x = *(const float *)a, y = *(const float *)b; return x < y ? -1 : x > y; }
static float middle(const float *v, int n) { static float copy[MANY]; memcpy(copy, v, n * sizeof *v); qsort(copy, n, sizeof *v, by_size); return n ? copy[n / 2] : 0; }
static float within(float v, float low, float high) { return v < low ? low : v > high ? high : v; }

/* Which page is this? `piece` leans above 0 for each bit of the format word that looks like a 1. */
static int which(const float *piece) {
  uint64_t word = 0; format f; int i, j, weak[10], tries;
  for (i = 0; i < 63; i++) if (piece[i] > 0) word |= (uint64_t)1 << i;
  if (format_unpack(word, &f)) { known = f; return 1; }
  if (known.across) { /* a page of the document we already know: the one that fits best */
    float first = -1e9f, second = -1e9f, all = 0; int best = 0;
    for (i = 0; i < 63; i++) all += fabsf(piece[i]);
    f = known;
    for (f.sheet = 0; f.sheet < f.sheets; f.sheet++) {
      uint64_t w = format_pack(&f); float a = 0;
      for (i = 0; i < 63; i++) a += w >> i & 1 ? piece[i] : -piece[i];
      if (a > first) { second = first; first = a; best = f.sheet; } else if (a > second) second = a;
    }
    if (first > .5f * all && (known.sheets == 1 || first - second > .06f * all)) { known.sheet = best; return 1; }
  }
  /* Otherwise a few of the bits we are least sure of may be wrong. */
  for (i = 0; i < 10; i++) {
    weak[i] = -1;
    for (j = 0; j < 63; j++) { int k, had = 0; for (k = 0; k < i; k++) had |= weak[k] == j; if (!had && (weak[i] < 0 || fabsf(piece[j]) < fabsf(piece[weak[i]]))) weak[i] = j; }
  }
  for (tries = 1; tries < 1024; tries++) {
    uint64_t w = word;
    if (__builtin_popcount(tries) > 4) continue;
    for (i = 0; i < 10; i++) if (tries >> i & 1) w ^= (uint64_t)1 << weak[i];
    if (format_unpack(w, &f) && f.sheets <= 16 && f.across * 2 > f.down && f.across < f.down * 2 && (int64_t)f.groups * Z < code_bits(&f)) { known = f; return 1; }
  }
  return 0;
}

/* Finds the marks if a cell is about `cell` pixels, and places them. Returns the size it turned out to be, or 0. */
static float place(float cell, sight *s) {
  static uint64_t *words;
  float bend[2][2], best = 0, t[45], piece[63], u[2] = {0, 0}, was = enough;
  int i, j, k, n, turn, best_turn = 0, off_r = 0, off_c = 0, id, w = W, h = H;
  const uint8_t *gray = pic; int stride = STRIDE;
  s->placed = 0;
  enough = was * .75f;
  marks = 0;
  search(0, 0, w, h, cell * .9f);
  { /* keep them in order down the page, which add_mark relies on */
    static mark first[MANY]; int a = marks, b, c2 = 0, d = 0; memcpy(first, found, a * sizeof *first); marks = 0; search(0, 0, w, h, cell * 1.08f); b = marks;
    { static mark second[MANY]; memcpy(second, found, b * sizeof *second); marks = 0; while (c2 < a || d < b) add_mark(d >= b || (c2 < a && first[c2].y <= second[d].y) ? first[c2++] : second[d++]); } }
  for (i = 0; i < marks; i++) centre(&found[i]);
  for (i = j = 0; i < marks; i++) if (found[i].x > 0 && found[i].y > 0 && found[i].x < w - 1 && found[i].y < h - 1) found[j++] = found[i];
  marks = j;
  s->marks = marks;
  if (marks < 4) return 0;
  /* The picture, smoothed over part of a cell when there are pixels to spare. */
  if (soft_room < (size_t)w * h) { soft_room = (size_t)w * h; soft = realloc(soft, soft_room * 4); }
  { int half = cell > 7 ? 2 : cell > 4 ? 1 : 0;
    for (j = 0; j < h; j++) for (i = 0; i < w; i++) soft[(size_t)j * w + i] = half ? box(i, j, half) : gray[(size_t)j * stride + i]; }
  /* The most common step from one mark to the next. */
  make_bins(cell * PITCH * .75f);
  { int bestn = 0, tries = marks > 60 ? 60 : marks;
    for (i = 0; i < marks; i++) found[i].on = 0;
    id = 0;
    for (k = 0; k < tries && bestn < marks * .6f; k++) {
      int seed = (int)((marks / 2 + (int64_t)k * 7919) % marks), z;
      for (z = 0; z < marks; z++) {
        float dx = found[z].x - found[seed].x, dy = found[z].y - found[seed].y, d = sqrtf(dx * dx + dy * dy);
        int got;
        if (d < cell * PITCH * .7f || d > cell * PITCH * 1.35f || dx < 0 || fabsf(dy) > dx) continue;
        /* a neighbour one way must have one the other way too */
        if (nearest(found[seed].x - dy, found[seed].y + dx, d * .15f) < 0 && nearest(found[seed].x + dy, found[seed].y - dx, d * .15f) < 0) continue;
        got = walk(seed, dx, dy, ++id);
        if (got > bestn) { bestn = got; best_turn = seed; u[0] = dx; u[1] = dy; }
      }
    }
    if (bestn < 4) return 0;
    walk(best_turn, u[0], u[1], ++id);
    for (i = j = 0; i < marks; i++) if (found[i].on == id && abs(found[i].row) < 127 && abs(found[i].col) < 127) found[j++] = found[i];
    marks = j; }
  memset(grid, -1, sizeof grid);
  for (i = 0; i < marks; i++) if (abs(found[i].row) < 128 && abs(found[i].col) < 128) grid[found[i].row + 128][found[i].col + 128] = i;
  /* Which part of the page is it, and which way up? */
  if (!words) { words = malloc(SPAN * SPAN * sizeof *words); for (i = 0; i < SPAN * SPAN; i++) words[i] = place_word(i / SPAN, i % SPAN); }
  best = 0; best_turn = -1;
  for (turn = 0; turn < 4; turn++) {
    int tried = 0;
    for (k = 0; k < marks && tried < 10; k++) {
      int z = (int)((int64_t)k * 5501 % marks), top = 0; float hit = 0;
      if (marks % 5501 == 0) z = k;
      if (!tag(z, turn, t)) continue;
      tried++;
      for (i = 0; i < SPAN * SPAN; i++) { float a = agree(t, words[i], WHERE); if (a > hit) { hit = a; top = i; } }
      { /* does the rest of the grid agree? */
        int gr = found[z].row, gc = found[z].col, r0, c0, used = 0; float total = 0;
        int rr = turn == 0 ? gr : turn == 1 ? -gc : turn == 2 ? -gr : gc, cc = turn == 0 ? gc : turn == 1 ? gr : turn == 2 ? -gc : -gr;
        r0 = top / SPAN - rr; c0 = top % SPAN - cc;
        for (n = 0; n < marks && used < 40; n++) {
          int m = marks > 40 ? (int)((int64_t)n * 3571 % marks) : n, r, c; float o[45];
          gr = found[m].row; gc = found[m].col;
          r = r0 + (turn == 0 ? gr : turn == 1 ? -gc : turn == 2 ? -gr : gc); c = c0 + (turn == 0 ? gc : turn == 1 ? gr : turn == 2 ? -gc : -gr);
          if (!tag(m, turn, o)) continue;
          used++;
          if (r >= 0 && c >= 0 && r < SPAN && c < SPAN) total += agree(o, words[r * SPAN + c], WHERE);
        }
        if (used) total *= sqrtf(used);
        if (total > best) { best = total; best_turn = turn; off_r = r0; off_c = c0; }
      }
    }
  }
#ifdef DEBUG
  { static int h[12]; fprintf(stderr, "cell %.2f marks %d walked %d turn %d best %.2f\n", cell, s->marks, marks, best_turn, best); (void)h; }
#endif
  if (best_turn < 0 || best < .55f) return 0;
  s->rotation = best_turn;
  memset(bend, 0, sizeof bend);
  memset(at, -1, sizeof at); memset(piece, 0, sizeof piece);
  /* Keep only the marks whose tags say what their place says they should. Once the doubtful ones are gone,
   * their neighbours can be measured better, so go round again. */
  { static float sure[MANY], fit_of[MANY]; int go; float need = .35f, need_fit = .45f; /* less is asked of a blurry picture */
#define PLACE(k) r = off_r + (best_turn == 0 ? found[k].row : best_turn == 1 ? -found[k].col : best_turn == 2 ? -found[k].row : found[k].col), \
                 c = off_c + (best_turn == 0 ? found[k].col : best_turn == 1 ? found[k].row : best_turn == 2 ? -found[k].col : -found[k].row)
    for (go = 0; go < 3; go++) {
      for (k = 0; k < marks; k++) {
        int r, c; PLACE(k);
        sure[k] = r < 0 || c < 0 || r >= SPAN || c >= SPAN ? -9 : tag(k, best_turn, t) ? agree(t, words[r * SPAN + c], WHERE) : 0;
      }
      need = within(.5f * middle(sure, marks), .12f, .35f);
      for (k = 0; k < marks; k++) {
        int bad = sure[k] < need * (go == 2 ? 1 : go ? .6f : .3f);
        grid[found[k].row + 128][found[k].col + 128] = bad ? -1 : k;
      }
      /* A mark at the right-hand rim has no tag. Trust it if it sits where its neighbours point. */
      for (k = 0; k < marks; k++) {
        int d, votes = 0; static const int DR[4] = {0, 1, 0, -1}, DC[4] = {1, 0, -1, 0};
        if (sure[k] != 0) continue;
        for (d = 0; d < 4; d++) {
          int r1 = found[k].row + 128 + DR[d], c1 = found[k].col + 128 + DC[d], a, b;
          if (r1 < 1 || c1 < 1 || r1 > 254 || c1 > 254) continue;
          a = grid[r1][c1]; b = grid[r1 + DR[d]][c1 + DC[d]];
          if (a >= 0 && b >= 0 && sure[a] > .85f * need && sure[b] > .85f * need && hypotf(2 * found[a].x - found[b].x - found[k].x, 2 * found[a].y - found[b].y - found[k].y) < 1.2f * found[k].cell) votes++;
        }
        if (votes) { sure[k] = .5f; grid[found[k].row + 128][found[k].col + 128] = k; }
      }
    }
    for (go = 0; go < 2; go++) { for (k = 0; k < marks; k++) {
      int r, c, whole = 1; float u1[2], v1[2], a[2], b[2], fit; PLACE(k);
      if (sure[k] < need || !axes(k, u1, v1)) { grid[found[k].row + 128][found[k].col + 128] = -1; sure[k] = -1; continue; }
      for (i = 0; i < 2; i++) {
        a[i] = (best_turn == 0 ? u1[i] : best_turn == 1 ? v1[i] : best_turn == 2 ? -u1[i] : -v1[i]) / PITCH;
        b[i] = (best_turn == 0 ? v1[i] : best_turn == 1 ? -u1[i] : best_turn == 2 ? -v1[i] : u1[i]) / PITCH;
      }
      /* Past the rim of the page or the picture there is no tag, only the mark. */
      if (fits(found[k].x, found[k].y, a, b, 0, 1) < -.9f || (known.across && c == known.across - 1)) whole = 0;
      fit = settle(&found[k], a, b, words[r * SPAN + c], whole);
      fit_of[k] = whole ? fit : fit - .15f;
    }
      { static float good[MANY]; int n2 = 0; for (k = 0; k < marks; k++) if (sure[k] >= need) good[n2++] = fit_of[k]; need_fit = within(.7f * middle(good, n2), .25f, .45f); }
      for (k = 0; k < marks; k++) if (sure[k] >= need && fit_of[k] < need_fit) { grid[found[k].row + 128][found[k].col + 128] = -1; sure[k] = -1; }
    }
    for (k = 0; k < marks; k++) {
      int r, c; PLACE(k);
      if (sure[k] < need) continue;
      AT(r, c) = k; s->placed++;
    }
    /* One that sits away from the line between its neighbours has settled in the wrong place. */
    { static float off[SPAN][SPAN], bow[4][MANY]; int r, c, again, way, n2[2] = {0, 0};
      /* A tilted page bends the line a little, everywhere alike. Measure that first. */
      for (r = 0; r < SPAN; r++) for (c = 0; c < SPAN; c++) for (way = 0; way < 2; way++) {
        int dr = way, dc = !way; mark *m, *p, *q;
        if (!has(r, c) || !has(r - dr, c - dc) || !has(r + dr, c + dc)) continue;
        m = &found[AT(r, c)]; p = &found[AT(r - dr, c - dc)]; q = &found[AT(r + dr, c + dc)];
        bow[way][n2[way]] = (p->x + q->x) / 2 - m->x; bow[way + 2][n2[way]++] = (p->y + q->y) / 2 - m->y;
      }
      for (way = 0; way < 2; way++) { bend[way][0] = middle(bow[way], n2[way]); bend[way][1] = middle(bow[way + 2], n2[way]); }
      for (go = 0, again = 1; again && go < 6; go++) {
        again = 0;
        for (r = 0; r < SPAN; r++) for (c = 0; c < SPAN; c++) {
          off[r][c] = 0;
          for (way = 0; has(r, c) && way < 2; way++) {
            int dr = way, dc = !way; mark *m = &found[AT(r, c)], *p, *q; float d;
            if (!has(r - dr, c - dc) || !has(r + dr, c + dc)) continue;
            p = &found[AT(r - dr, c - dc)]; q = &found[AT(r + dr, c + dc)];
            d = hypotf((p->x + q->x) / 2 - m->x - bend[way][0], (p->y + q->y) / 2 - m->y - bend[way][1]) / (cell + .7f * hypotf(bend[way][0], bend[way][1]));
            if (d > off[r][c]) off[r][c] = d;
          }
        }
        for (r = 0; r < SPAN; r++) for (c = 0; c < SPAN; c++) {
          int i2, j2, most = 1;
          if (off[r][c] < .9f) continue;
          for (i2 = -1; i2 <= 1; i2++) for (j2 = -1; j2 <= 1; j2++)
            if (r + i2 >= 0 && c + j2 >= 0 && r + i2 < SPAN && c + j2 < SPAN && off[r + i2][c + j2] > off[r][c]) most = 0;
          if (most) { AT(r, c) = -1; s->placed--; again = 1; }
        }
      }
    }
    /* A mark lost to blur or dirt belongs where its neighbours point. Look for its pattern there, less strictly. */
    { int r, c, d, from = marks, last_row = known.across ? known.down : SPAN, last_col = known.across ? known.across : SPAN;
      static const int DR[4] = {0, 1, 0, -1}, DC[4] = {1, 0, -1, 0};
      for (go = 0; go < 3; go++) for (r = 0; r < last_row; r++) for (c = 0; c < last_col; c++) {
        float x = 0, y = 0, a[2], b[2], n2 = 0, fit; int between = 0, na = 0, nb = 0; mark m;
        if (has(r, c) || marks >= MANY) continue;
        a[0] = a[1] = b[0] = b[1] = 0;
        for (d = 0; d < 4; d++) {
          mark *p, *q; float weight; int r1 = r + DR[d], c1 = c + DC[d];
          if (!has(r1, c1)) continue;
          p = &found[AT(r1, c1)];
          if (d < 2 && has(r - DR[d], c - DC[d])) { /* one on either side */
            float *step = d ? b : a;
            q = &found[AT(r - DR[d], c - DC[d])]; weight = 4; between = 1;
            x += weight * ((p->x + q->x) / 2 - bend[d][0]); y += weight * ((p->y + q->y) / 2 - bend[d][1]); n2 += weight;
            step[0] += (p->x - q->x) / 2; step[1] += (p->y - q->y) / 2; if (d) nb++; else na++;
          } else if (has(r1 + DR[d], c1 + DC[d])) { /* two in a row */
            float *step = d % 2 ? b : a; int way = d < 2 ? 1 : -1;
            q = &found[AT(r1 + DR[d], c1 + DC[d])];
            x += 2 * p->x - q->x + 2 * bend[d % 2][0]; y += 2 * p->y - q->y + 2 * bend[d % 2][1]; n2 += 1;
            step[0] += way * (q->x - p->x); step[1] += way * (q->y - p->y); if (d % 2) nb++; else na++;
          }
        }
        if (!na || !nb) continue;
        for (i = 0; i < 2; i++) { a[i] /= na * PITCH; b[i] /= nb * PITCH; }
        memset(&m, 0, sizeof m); m.x = x / n2; m.y = y / n2; m.cell = cell;
        x = m.x; y = m.y;
        if (x < 5 * cell || y < 5 * cell || x > w - 5 * cell || y > h - 5 * cell) continue;
        fit = settle(&m, a, b, words[r * SPAN + c], !(known.across && c == known.across - 1));
        if (fit < (between ? .22f : .35f) || hypotf(m.x - x, m.y - y) > (between ? 1.5f : 2.5f) * cell) continue;
        AT(r, c) = marks; found[marks++] = m; s->placed++;
      }
      marks = from; /* the format word is read from the sure ones only */
    }
    /* The other nine cells of a tag say what kind of page this is. Learn from the cells already known how the
     * blur mixes each one with its neighbours, then read them. */
    { enum { MIX = 26 }; static float A[MIX * MIX]; float B[MIX]; int step, x, y, fx, fy;
      memset(A, 0, sizeof A); memset(B, 0, sizeof B);
      for (step = 0; step < 2; step++) {
        for (k = 0; k < marks; k++) {
          int r, c; float u1[2], v1[2], a[2], b[2], v[MARK][MARK + TAG_W][MIX], mean = 0, sq = 0; uint64_t word; PLACE(k);
          if (sure[k] < need || !axes(k, u1, v1)) continue;
          for (i = 0; i < 2; i++) {
            a[i] = (best_turn == 0 ? u1[i] : best_turn == 1 ? v1[i] : best_turn == 2 ? -u1[i] : -v1[i]) / PITCH;
            b[i] = (best_turn == 0 ? v1[i] : best_turn == 1 ? -u1[i] : best_turn == 2 ? -v1[i] : u1[i]) / PITCH;
          }
          word = words[r * SPAN + c];
          if (fits(found[k].x, found[k].y, a, b, word, 1) < need_fit * .9f) continue;
          for (y = 0; y < MARK; y++) for (x = 0; x < MARK + TAG_W; x++) {
            for (i = fy = 0; fy < 5; fy++) for (fx = 0; fx < 5; fx++, i++) {
              float dx = x - 4 + (fx - 2) * .5f, dy = y - 4 + (fy - 2) * .5f;
              v[y][x][i] = pixel(found[k].x + dx * a[0] + dy * b[0], found[k].y + dx * a[1] + dy * b[1]);
            }
            mean += v[y][x][12]; sq += v[y][x][12] * v[y][x][12];
          }
          mean /= MARK * (MARK + TAG_W); sq = sqrtf(sq / (MARK * (MARK + TAG_W)) - mean * mean) + 1;
          for (y = 0; y < MARK; y++) for (x = 0; x < MARK + TAG_W; x++) {
            int z = y * TAG_W + x - MARK; float want, *q = v[y][x];
            for (i = 0; i < 25; i++) q[i] = (mean - q[i]) / sq;
            q[25] = 1;
            if (x < MARK) want = x >= 2 && x < 7 && y >= 2 && y < 7 ? 1 : -1;
            else if (z < WHERE) want = word >> z & 1 ? 1 : -1;
            else {
              if (step) { float o = 0; for (i = 0; i < MIX; i++) o += q[i] * B[i]; piece[(r * 3 + c) % PIECES * 9 + z - WHERE] += o; }
              continue;
            }
            if (!step) for (i = 0; i < MIX; i++) { for (j = 0; j <= i; j++) A[i * MIX + j] += q[i] * q[j]; B[i] += q[i] * want; }
          }
        }
        if (!step) { for (i = 0; i < MIX; i++) A[i * MIX + i] += 1; if (!solve(A, B, MIX)) return 0; }
      } }
  }
  if (!which(piece)) return 0;
#ifdef DEBUG
  fprintf(stderr, "  placed %d\n", s->placed);
#endif
  s->f = known;
  { float steps = 0; int count = 0;
    for (i = 0; i < SPAN; i++) for (j = 0; j < SPAN - 1; j++) if (has(i, j) && has(i, j + 1)) {
      mark *a = &found[AT(i, j)], *b = &found[AT(i, j + 1)];
      steps += hypotf(a->x - b->x, a->y - b->y); count++;
    }
    return count ? steps / count / PITCH : 0; }
}

int look(const uint8_t *gray, int w, int h, int stride, sight *s) {
  static int32_t *map; static format mapped;
  float cell = 0, told = 0;
  int i, j;
  memset(s, 0, sizeof *s);
  hint_count = 0;
  memset(tiles, 0, sizeof tiles);
  pic = gray; W = w; H = h; STRIDE = stride;
  if (w < 64 || h < 64) return 0;
  if (room < (size_t)(w + 1) * (h + 1)) { room = (size_t)(w + 1) * (h + 1); sum = realloc(sum, room * 4); }
  memset(sum, 0, (w + 1) * 4);
  for (j = 0; j < h; j++) {
    const uint8_t *p = gray + (size_t)j * stride; uint32_t run = 0, *o = sum + (size_t)(j + 1) * (w + 1);
    o[0] = 0;
    for (i = 0; i < w; i++) { run += p[i]; o[i + 1] = o[i + 1 - (w + 1)] + run; }
  }
  /* How big is a cell? Marks come one to every PITCH x PITCH cells. Start from the largest size, because a lone
   * dot looks like a small mark, and stop where marks begin to show. That is about 1.55 times the true size. */
  { float size, first = 0;
    int q;
    static const float TRY[9] = {1, .9f, 1.12f, .8f, 1.25f, .71f, 1.4f, .63f, 1.6f};
    static float last; /* pictures come in rows, so the last size is the best guess */
    int doubts = 0;
    for (size = (w < h ? w : h) / 90.f < 14 ? (w < h ? w : h) / 90.f : 14; ; size /= 1.1f) {
      static const float PX[5] = {.5f, .25f, .75f, .25f, .75f}, PY[5] = {.5f, .25f, .25f, .75f, .75f};
      float half = 110 * size, area; int p, count = 0, got = 0;
      if (last > 0) goto guess;
      if (size <= 2) return 0;
      if (half > w * .5f) half = w * .5f;
      if (half > h * .5f) half = h * .5f;
      threshold(size);
      for (p = 0; p < (half * 2 > w * .6f && half * 2 > h * .6f ? 1 : 5); p++) {
        marks = 0;
        search((int)(PX[p] * w - half), (int)(PY[p] * h - half), (int)(PX[p] * w + half), (int)(PY[p] * h + half), size);
        got += marks; count++;
      }
      area = count * (2 * half - 10 * size) * (2 * half - 10 * size);
      if (got * PITCH * PITCH * size * size / area <= .5f) continue;
      if (got < 3 && ++doubts > 4) continue; /* a speck can look like a mark, but don't chase every one */
    guess:
    first = last > 0 ? last : size / 1.55f;
    for (q = 0; q < 9; q++) {
      float use = first * TRY[q], is;
      if (use < 1.2f) continue;
      threshold(use);
      is = place(use, s);
      if (is > 0 && (is > use * 1.08f || is < use * .92f)) { int before = s->placed; float again; threshold(is); again = place(is, s); if (again <= 0 || s->placed < before) { threshold(use); again = place(use, s); } is = again; }
      if (is > 0) { cell = is; break; }
      if (last > 0 && q == 2) { last = 0; return look(gray, w, h, stride, s); }
    }
    last = cell;
    if (cell > 0) break; /* else it was not the size after all: go on down */
    } }
  if (memcmp(&known, &mapped, sizeof known)) { map = realloc(map, (size_t)sheet_width(&known) * sheet_height(&known) * 4); cell_map(&known, map); mapped = known; }
  warm = 0;
  { int gave = 0; float steps = 0; int stepn = 0;
    for (i = 0; i < known.down - 1; i++) for (j = 0; j < known.across - 1; j++) {
      float got;
      if (!has(i, j) || !has(i + 1, j) || !has(i, j + 1) || !has(i + 1, j + 1)) continue;
      { mark *a = &found[AT(i, j)], *b = &found[AT(i, j + 1)]; steps += hypotf(a->x - b->x, a->y - b->y); stepn++; }
      got = tile(&known, i, j, map);
      if (got > 0) { tiles[i * (known.across - 1) + j] = 1; told += got; gave++; }
    }
    s->tiles = gave;
    s->cell = stepn ? steps / stepn / PITCH : cell;
    s->quality = hint_count ? told / hint_count : 0; }
  return s->tiles;
}
void expect(const format *f) { known = *f; }
int seen(const hint **out) { *out = hints; return hint_count; }
const uint8_t *tiles_seen(void) { return tiles; }
