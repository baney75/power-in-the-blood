/* The whole Bible as one file, for boards that hand it out: over Wi-Fi as a download, or as a USB
 * drive. The file isn't stored anywhere. Any part of it is written out when it's asked for, and
 * sizes.h, which `build.sh micro` makes with measure.c, says how long each part will be. */
#ifndef PW_BOOK_H
#define PW_BOOK_H
#include "power.h"
#ifdef __cplusplus
extern "C" {
#endif

enum { PW_WEB_FILE, PW_TEXT_FILE, PW_FILES };

/* A file is this many parts: a beginning, each chapter, and an end. */
#define PW_PARTS (PW_CHAPTERS + 2)
void pw_part(int file, int part, pw_out out, void *me);
unsigned long pw_file_size(int file);

/* Where a reader is in a file. Start with zeros. */
typedef struct { int part; unsigned long at; } pw_spot;
/* Copies n bytes from `at` on. Reading in order is quickest. */
void pw_file_read(int file, pw_spot *spot, unsigned long at, char *to, unsigned n);

/* A USB drive with both files on it, that can't be written to. Blocks are 512 bytes. */
extern const unsigned long pw_disk_blocks;
void pw_disk_read(unsigned long block, unsigned offset, char *to, unsigned n);

/* A small web server's pages. Give pw_ask the first line of a request ("GET /c5 HTTP/1.1") and the
 * address the board answers at ("192.168.4.1"), then call pw_answer until it returns 0. Each call
 * writes a part of the answer, so that a long one needn't keep others waiting. */
typedef struct { int kind, n, part; const char *host; char words[100]; } pw_visit;
void pw_ask(pw_visit *v, const char *line, const char *host);
int pw_answer(pw_visit *v, pw_out out, void *me);

#ifdef __cplusplus
}
#endif
#endif
