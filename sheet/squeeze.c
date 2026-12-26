/* squeeze IN OUT presses what words.py wrote, opens it again, and compares every word. */
#include "press.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t *want, at, total, wrong;
static char **words;
static void say(void *me, const char *w, int caps, int is_word) {
  (void)me; (void)is_word;
  if (at >= total || strcmp(words[want[at] >> 2], w) || caps != (int)(want[at] & 3)) wrong++;
  at++;
}
static int get(void *to, size_t size, FILE *f) { return fread(to, 1, size, f) == size; }

int main(int argc, char **argv) {
  FILE *f = argc == 3 ? fopen(argv[1], "rb") : 0;
  uint32_t head[3], i; int size[256]; uint8_t shape[512], *out; char *text; size_t n;
  if (!f) { fprintf(stderr, "squeeze IN OUT\n"); return 1; }
  if (!get(head, 12, f) || !get(size, sizeof size, f) || !get(shape, 512, f)) return 1;
  text = malloc(head[2]); want = malloc((size_t)head[1] * 4); words = malloc(head[0] * sizeof *words); out = malloc((size_t)head[1] * 4 + 65536);
  if (!get(text, head[2], f) || !get(want, (size_t)head[1] * 4, f)) return 1;
  fclose(f);
  for (i = 0; i < head[0]; i++) { words[i] = text; text += strlen(text) + 1; }
  n = press((const char **)words, head[0], size, shape, want, head[1], out);
  total = head[1];
  if (!n || !unpress(out, n, say, 0, 0) || at != total || wrong) { fprintf(stderr, "It didn't come back the same\n"); return 1; }
  f = fopen(argv[2], "wb");
  if (!f || fwrite(out, 1, n, f) != n || fclose(f)) return 1;
  printf("%u words in %zu bytes, and back again\n", total, n);
  return 0;
}
