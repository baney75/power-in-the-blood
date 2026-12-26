/* The Wi-Fi side of a board that has lwIP but no Arduino: addresses, names and pages. */
#ifndef AIR_H
#define AIR_H
void air_start(void);
/* Call often. Sends whoever is ready the next part of a page. */
void air_serve(void);
/* You supply this. It lets the network, and anything else that can't wait, get on with its work. */
extern void breathe(void);
#endif
