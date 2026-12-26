#ifndef PW_PRESS_H
#define PW_PRESS_H
#include <stddef.h>
#include <stdint.h>
/* The file starts with 'P', 'W' and this. Pages on paper last, so anything that changes a guess needs a new number,
 * and the reader must keep opening the old ones. */
enum { PRESS_VERSION = 1 };
/* `words` in order of kind, `size` words in each of 256 kinds, `shape` the tree of kinds (511 yes or no's, top down).
 * A token is word * 4 + capitals. */
size_t press(const char **words, int count, const int *size, const uint8_t *shape, const uint32_t *tokens, uint32_t n, uint8_t *out);
extern size_t press_front; /* bytes the word list took */
int unpress(const uint8_t *in, size_t len, void (*say)(void *me, const char *word, int caps, int is_word), void (*tell)(uint32_t done, uint32_t all), void *me);
/* The text with its marks; see bible.c. */
char *bible_text(const uint8_t *in, size_t len, size_t *n, void (*tell)(uint32_t, uint32_t));
#endif
