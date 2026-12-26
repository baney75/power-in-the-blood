/* Turns the words back into text with marks in it, one chapter after another:
 *   a new paragraph is a line break, its kind ("p", "q1", "s1", ...) and a tab
 *   \1 note \2, \3 words of Christ \4, \5 a verse begins, \6 this translation leaves a verse out, \7 end of chapter */
#include "press.h"
#include <stdlib.h>
#include <string.h>

typedef struct { char *text; size_t n, room; int word, held, stack; } sheet_text;
static void put(sheet_text *t, const char *s, size_t n) {
  if (t->n + n + 1 > t->room) t->text = realloc(t->text, t->room += t->room ? 1 << 20 : 5000000);
  memcpy(t->text + t->n, s, n); t->n += n;
}
static void say(void *me, const char *w, int caps, int is_word) {
  sheet_text *t = me;
  if (*w == '\\' && !strcmp(w, "\\end")) { put(t, "\7", 1); t->word = 0; return; }
  if (*w == '\\') { put(t, "\n", 1); put(t, w + 1, strlen(w) - 1); put(t, "\t", 1); t->word = 0; return; }
  if (!strcmp(w, "V")) { put(t, t->word ? " \5" : "\5", t->word ? 2 : 1); t->word = 0; return; }
  if (!strcmp(w, "SKIP")) { put(t, "\6", 1); return; }
  if (*w == 1) { put(t, w, 1); t->held = t->word; t->word = 0; return; }
  if (*w == 2) { put(t, w, 1); t->word = t->held; return; }
  if (*w == 3 || *w == 4) {
    /* The space between two words goes before the red starts. */
    if (*w == 3 && t->word == 1) { t->word = 2; }
    put(t, w, 1); return;
  }
  if (!*w) { t->word = 0; return; } /* the next word joins on */
  if (is_word) {
    size_t at, n = strlen(w); int i;
    if (t->word) put(t, " ", 1);
    at = t->n;
    put(t, w, n);
    for (i = 0; caps && i < (caps == 2 ? (int)n : 1); i++) {
      unsigned char *c = (unsigned char *)t->text + at + i;
      if (*c >= 'a' && *c <= 'z') *c -= 32;
      else if (*c == 0xC3 && c[1] >= 0xA0) { c[1] -= 32; i++; }
    }
    t->word = 1;
  } else { put(t, w, strlen(w)); t->word = 0; }
}
char *bible_text(const uint8_t *in, size_t len, size_t *n, void (*tell)(uint32_t, uint32_t)) {
  sheet_text t = {0};
  if (!unpress(in, len, say, tell, &t)) { free(t.text); return 0; }
  put(&t, "", 1);
  *n = t.n - 1;
  return t.text;
}
