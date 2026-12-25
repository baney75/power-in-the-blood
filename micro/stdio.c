/* The small version on anything with a C compiler, however old or odd:
 *     cc -O2 stdio.c power.c -o power && ./power john 3:16
 * With no arguments it answers one line at a time, as it would over a serial cable. */
#include "power.h"
#include <stdio.h>
#include <string.h>

static void out(void *me, const char *s, unsigned n) { (void)me; fwrite(s, 1, n, stdout); }

int main(int argc, char **argv) {
  char line[256] = "";
  int i;
  for (i = 1; i < argc; i++)
    if (strlen(line) + strlen(argv[i]) + 2 < sizeof line) { if (i > 1) strcat(line, " "); strcat(line, argv[i]); }
  if (argc > 1) { pw_command(line, PW_COLOR, 72, out, 0); return 0; }
  while (printf("> "), fflush(stdout), fgets(line, sizeof line, stdin)) {
    line[strcspn(line, "\r\n")] = 0;
    pw_command(line, PW_COLOR, 72, out, 0);
  }
  return 0;
}
