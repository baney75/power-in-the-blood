/* A page of dots that holds a file, for a camera to read. See README.md for the format. */
#ifndef PW_SHEET_H
#define PW_SHEET_H
#include <stdint.h>
#include <stddef.h>

enum {
  PITCH = 81,       /* cells from one mark to the next */
  MARK = 9,         /* a mark is 9 x 9: a black 5 x 5 with white around it */
  TAG_W = 5,        /* the 9 x 5 cells to its right say where on the page it is */
  WHERE = 36,       /* cells of a tag that hold the place; the other 9 hold a piece of the format word */
  PIECES = 7,
  Z = 1024          /* the code works on this many checks at once */
};

typedef struct {
  int across, down;     /* marks across and down */
  int sheet, sheets;    /* this page, and how many there are */
  int groups;           /* data on all pages, in groups of Z bits */
} format;

int sheet_width(const format *f);
int sheet_height(const format *f);
uint64_t format_pack(const format *f);          /* 63 bits */
int format_unpack(uint64_t w, format *f);       /* 0 if it isn't one */
uint64_t place_word(int row, int col);          /* the WHERE cells for the mark at row, col */

/* Calls back for every cell of a page that holds data, with its bit number in the code. */
int data_cells(const format *f);                /* on one page */
int code_bits(const format *f);                 /* on all pages, a multiple of Z */
void cell_map(const format *f, int32_t *map);   /* width * height: the bit number, or -1 */

/* The error-correcting code: k data bits, n in all. Bits are one to a byte. */
typedef struct {
  int k, n, m, q, edges;
  int32_t *start;       /* q + 1: where each layer's edges begin */
  int32_t *group, *turn;
} code;
code *code_new(int k, int n);
void code_free(code *c);
void code_encode(const code *c, uint8_t *bits); /* fills in bits k..n */
/* Works on n beliefs (positive means 0); returns the rounds it took, or -1. */
int code_decode(const code *c, int16_t *belief, int8_t *notes, int rounds, int *unhappy);
size_t code_notes(const code *c);

/* Writing: see draw.c. */
uint32_t crc32(const uint8_t *p, size_t n);
void scramble(uint8_t *bits, int k);
uint8_t *pages_bits(format *f, const uint8_t *file, size_t n);
void page_draw(const format *f, const uint8_t *bits, uint8_t *out);

/* Reading a picture: adds what it sees to `belief`, one signed byte for every bit of the code. */
typedef struct {
  int marks, placed, tiles;     /* what was found */
  float cell;                   /* pixels to a cell */
  float quality;                /* 0 to 1: how much each cell seen tells us */
  int rotation;
  format f;
} sight;
int look(const uint8_t *gray, int w, int h, int stride, sight *s);
void expect(const format *f); /* what to assume of a picture too small to say */
typedef struct { int32_t bit; float belief; } hint;
/* After a look that worked: every cell seen. Returns how many; the array belongs to the reader. */
int seen(const hint **out);
/* For tiles, 1 where a tile was read, across-1 by down-1. */
const uint8_t *tiles_seen(void);
#endif
