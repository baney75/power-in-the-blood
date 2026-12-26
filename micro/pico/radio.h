/* Bluetooth: takes lines, hands back answers. */
#ifndef RADIO_H
#define RADIO_H
void radio_start(void);
/* Call often. Sends the next piece of an answer, or starts on the next question. */
void radio_serve(void);
#endif
