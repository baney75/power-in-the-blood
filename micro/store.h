/* How to read what's kept in flash. Most chips see flash as memory, so these are plain reads. For one
 * that doesn't, define all of these before this. */
#ifndef PW_STORE_H
#define PW_STORE_H
#if defined(ESP8266)
/* This one sees 1 MB of its flash, four bytes at a time, so the packed text goes elsewhere and is read
 * through pw_data_u16, which arduino/power/power.ino has. */
#include <pgmspace.h>
#define PW_FLASH PROGMEM
#define PW_READ32(p) pgm_read_dword(p)
#define PW_READ16(p) pgm_read_word(p)
#define PW_READ8(p) pgm_read_byte(p)
#define PW_DATA_ELSEWHERE
#endif
#ifndef PW_FLASH
#define PW_FLASH
#endif
#ifndef PW_READ32
#define PW_READ32(p) (*(p))
#define PW_READ16(p) (*(p))
#define PW_READ8(p) (*(p))
#endif
#ifdef PW_DATA_ELSEWHERE
#ifdef __cplusplus
extern "C"
#else
extern
#endif
unsigned pw_data_u16(unsigned long at); /* two bytes of pw_data, low one first */
#endif
#endif
